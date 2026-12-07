#pragma once
#include <atomic>
#include <array>
#include <algorithm>
using namespace LydD::Buffers;
using namespace LydD::Windower;
namespace LydD {
namespace Delay {

    template <typename T = float>
    T Concat_Block(T* blk, int count) {
        T co = 0;
        for (int i = 0; i < count; ++i) {
            co += blk[i];
        }
        return co;
    }
    
    //no helpers so dont change times much ya know
    template <typename T = float, size_t S = 44100, int N_CHAN = 2>
    struct Static_Nchannel_DelayLine : IndexDoubleRing<FrameStereo<T, N_CHAN>, S> {
        FrameStereo<T, N_CHAN> delay_samples;
        FrameStereo<T, N_CHAN> Wet;

        Static_Nchannel_DelayLine() {
            delay_samples = FrameStereo<T, N_CHAN>(S);
        }
        Static_Nchannel_DelayLine(T ds[N_CHAN]) {
            set_delays(ds);
        }
        void clear() {
            Wet = T(0);
            IndexDoubleRing<FrameStereo<T, N_CHAN>, S>::clear();
        }
        void collate_frame(std::array<FrameStereo<T, N_CHAN>, N_CHAN> frms, FrameStereo<T, N_CHAN>* output) {
            //for each channel, run the pointed array pulling out each lane at a time
            for (int c = 0; c < N_CHAN; ++c) {
                output[c] = frms[c][c];
            }
        }

        FrameStereo<T, N_CHAN> pull_indices() {
            //each delay time of course returns a whole frame
            std::array<FrameStereo<T, N_CHAN>, N_CHAN> read;
            for (int i = 0; i < N_CHAN; ++i) {
                read[i] = this->ReadFromIndexF(delay_samples[i]);
            }
            FrameStereo<T, N_CHAN> write;
            this->collate_frame(read, &write);
            return write;
        }


        void set_delays(T d[N_CHAN]) {
            this->delay_samples = FrameStereo<T, N_CHAN>(d);
        }
        void Push(FrameStereo<T, N_CHAN> in) {        
            this->Write(in);
        }        
        void Push(T in) {
            FrameStereo<T, N_CHAN> inf(in);
            this->Push(inf);
        }
        //optional return of channel sum
        void Process(T* sum = nullptr) {
            this->Wet = pull_indices();
            if (sum) *sum = (T)Wet;
        }
        FrameStereo<T, N_CHAN> Get_Wet() {
            return this->Wet;
        }
    };
    
    //buffer types set at compile time
    template <typename T = float, size_t S = 44100, size_t D = 2048, int N_CHAN = 2, 
                            typename IN_TYPE = IndexDoubleRing<FrameStereo<T, N_CHAN>, S>, 
                            typename OUT_TYPE = IndexDoubleRing<FrameStereo<T, N_CHAN>, D> >
    struct CF_DelayLine {
        //ints for easy iterating
        static const int SI = S;
        static const int DI = D;
        static const int SS = S * 2;
        static const int DD = D * 2;
        const int dd = D / 2;

        //buffers
        IN_TYPE inBuf;
        OUT_TYPE outBuf[2];
        //window -- applied to output buffers
        WindowArray<FrameStereo<T>, D> _blockWindow;

        T fractionaldelay[N_CHAN];
        size_t delayinSamples[N_CHAN];
        size_t freezeLoop;

        //update time slower than even the buffer switches, smoother
        std::atomic<bool> buffer_switch;
        rack::dsp::BooleanTrigger _switchTick;
        int max_ticks = 8;
        int tick_count = 0;
        bool updateTime = false;

        //saved as array for if user doesnt want to natively use Frames
        T Wet[N_CHAN];

        void clear() {
            for (int b = 0; b < N_CHAN; ++b) {
                Wet[b] = 0;
            }

            this->inBuf.clear();
            this->outBuf[0].clear();
            this->outBuf[1].clear();
            this->buffer_switch.store(false);
            this->_blockWindow.clearOutput();
        }

        CF_DelayLine() {

            this->_blockWindow.generateWindow(Window_Types::HANN);
            this->clear();
        }
        ~CF_DelayLine() {
        }


        //******Wrappers for the buffers internal functions*******//
        //returns pointer to data from index (ind) behind current index w/ optional return of index value to given pointer ni
        // to be copied onto output buffer 
        virtual FrameStereo<T, N_CHAN>* read_input_data(size_t ind, size_t* ni = nullptr) {
            return this->inBuf.ReadBlockFromIndex(ind, ni);

        }
        //use this with n of samples used (to keep buffer unFrozen - must be timed/sized right for good sound)
        virtual void read_incr_input(size_t n = 1) {
            this->inBuf.ReadBlockIncr(n);
        }

        //returns pointer to the currently writable buffer to copy data onto at Writehead -- DST/consumer/output
        virtual FrameStereo<T, N_CHAN>* write_output_data() {
            return this->outBuf[buffer_switch].WriteToBlock();

        }

        //must call this after write_output_data has been used and before any other functions of this buffer if you want things to work
        virtual void write_incr_output(size_t n) {
            this->outBuf[buffer_switch].WriteBlockIncr(n);

        }

        //to pull individual channel lanes from frame blocks pulled from different times
        //each result frame is each successive channel from each succesive block
        // e.g. 2 channel frame gets 2 framegroups, at one index
        //    output channel 0 pulls from framegroup[0] channel[0]
        //    output channel 1 pulls from framegroup[1] channel[1]
        virtual void collate_frames(FrameStereo<T, N_CHAN>** framegroup, FrameStereo<T, N_CHAN>* output, int blksize) {
            std::array<T, N_CHAN> collate[blksize];
            //for each channel, run the pointed array pulling out each lane at a time
            //i think this is better cache addressing nested loop than the other way around
            for (int c = 0; c < N_CHAN; ++c) {
                for (int b = 0; b < blksize; ++b) {
                    collate[b][c] = framegroup[c][b][c];
                }
            }
            //apply Windowing at this stage
            for (int d = 0; d < blksize; ++d) {
                output[d] = FrameStereo<T, N_CHAN>(collate[d])* this->_blockWindow.getWindowInd(d);
            }
        }
        //checks if half a buffer has passed, and switches writing to the other. 
        // windowing in collate makes this process silent
        virtual void switch_buffers() {
            float rload = this->outBuf[buffer_switch]._Rhead.load() % D;
            bool sw = rload >= dd;
            bool tick = this->_switchTick.process(sw);
            if (tick) {
                this->buffer_switch.store(!this->buffer_switch);
                this->outBuf[buffer_switch].force_empty();
                if (this->tick_count == 0) {
                    for (int d = 0; d < N_CHAN; ++d) {
                        this->delayinSamples[d] = this->fractionaldelay[d];
                    }
                }
                this->tick_count = (this->tick_count + 1) % max_ticks;
            }
        }
        //pass a block from the input buffer into current output Buffer
        virtual void pass_block() {
            FrameStereo<T, N_CHAN>* read_input[N_CHAN];
            for (int i = 0; i < N_CHAN; ++i) {
                read_input[i] = this->read_input_data(this->delayinSamples[i]);
            }
            FrameStereo<T, N_CHAN>* write_output = this->write_output_data();
            this->collate_frames(read_input, write_output, DI);

            this->write_incr_output(D);

            this->read_incr_input(this->dd);


        }
        //shift one frame from a given output buffer(meant to be overlap-added)
        virtual FrameStereo<T, N_CHAN> shift_output(int which) {
            //reading from 0 delay here
            FrameStereo<T, N_CHAN> t = this->outBuf[which].ReadFromIndexF(0);
            return t;

        }

        //*****MAIN FUNCTIONS FOR EXTERNAL USE*****//

        //delaytime given in fractional samples
        //samples must be array of N_CHAN size
        virtual void setDelay(T* samples) {
            for (int n = 0; n < N_CHAN; ++n) {
                this->fractionaldelay[n] = rack::math::clamp(samples[n], float(DI), float(SI));
            }
        }
        //working natively with Frames
        virtual void PushInput(FrameStereo<T, N_CHAN> t) {
            inBuf.Write(t);
        }

        //t is array of one sample per channel, size N_CHAN
        virtual void PushInput(T* t) {
            FrameStereo<T, N_CHAN> frame = FrameStereo<T, N_CHAN>(t);
            this->PushInput(frame);
        }

        //call after pushInput
        virtual void BlockProcess() {
            this->switch_buffers();

            if (this->outBuf[this->buffer_switch].is_empty()) {
                this->pass_block();
            }
        }
        //call after blockProcess, for Frames
        //arranged like this so below function can look good
        virtual void CrossfadeOutput(FrameStereo<T, N_CHAN>* fade) {
            //overlap add output buffers
            for (int w = 0; w < 2; ++w) {
                if (!this->outBuf[this->buffer_switch].is_empty()) {
                    *fade += this->shift_output(w);
                }
            }
        }
        //returns pointer to internal Wet array of N_CHAN size
        virtual T* CrossfadeOutput() {
            FrameStereo<T, N_CHAN> f;
            this->CrossfadeOutput(&f);
            for (int i = 0; i < N_CHAN; ++i) {
                this->Wet[i] = f[i];
            }

            return this->Wet;
        }
    };



    //used to be essentially DoubleRingBuffer from VCV SDK but I required gut level changes.
    //manually indexable doubleRingBuffer with crossfading output buffers(no pitch shift on time changes)
    // freezable and reversible, also pitchable
    //inherently stereo delay, N_CHAN should be at least 2 
    // --uses FrameStereo internally, probably dont make this do Frames of Frames, but simd safe(i Think)
    // S determines size of input buffer, capping Maximum Delay Time in samples
    // D determines size of output buffers, capping  Minimum Delay Time in samples
    // 'S' AND 'D' SHOULD BE A POWER OF 2 (MUST BE IF USING SIMD), 'S' MUST BE AT LEAST TWICE 'D'
    //---- general call order ---- 
    // pushInput -> read_input_data & write_output_data -> collate_frames -> write_incr_output -> read_incr_input -> shift_output
    // but you have to do all the chacking yourself, so instead ::
    // PushInput -> BlockProcess -> CrossfadeOutput
    template <typename T = float, size_t S = 44100, size_t D = 2048, int N_CHAN = 2>
    struct Tricked_Out_CFDelayLine : CF_DelayLine<T, S, D, N_CHAN, 
                        ReverseFreezeDoubleRing<FrameStereo<T, N_CHAN>, S>,
                        Runaway_ReversePitchDoubleRing<FrameStereo<T, N_CHAN>, D>> {

        const int pitch_gap = S / 8;
        //pitch can only be global, indexes output buffers
        float Pitch;
        float pitchIncr[2];

        size_t freezeLoop;
        bool reverse_detect = false;
        bool freeze_detect = false;
        size_t reverse_loop;
        size_t freeze_loop;

        rack::dsp::BooleanTrigger _pitchTick;

        //states and checker
        bool StateChange = false;

        //for debug
        bool emptycatch = false;

        Tricked_Out_CFDelayLine() {
            if (D < 1024) this->max_ticks = 16;
            else this->max_ticks = 8;
        }
        //delete handled by base class
        ~Tricked_Out_CFDelayLine() {
        }

        //flip the same boolean whichever state changes  
        void detect_state(bool change, bool curr) {
            //if recent change  snap readhead to writehead (before, it should alredy be pretty close)
            if (curr != change) {
                //thisll help it last even longer 
                // - whenever a state change occurs both head get wrapped back inside the buffer
                this->inBuf.force_inside();
                this->inBuf.force_empty();
                //this will hold true thru one sample the moment 'change' changes
                this->StateChange = true;
                //*curr = change;
                return;
            }
            this->StateChange = false;
            return;
        }

        bool pitch_at_zero() {
            bool iszero = rack::math::isNear(this->outBuf[0].Pitch, 1.f);
            bool stable = this->outBuf[0].is_stable_pitch();
            bool moment = _pitchTick.process(iszero && stable);
            return moment;
        }

        //checks if half a buffer has passed, and switches writing to the other. windowing makes thies process silent
        void switch_buffers() override {
            float rload = this->outBuf[this->buffer_switch]._Rhead.load() % D;
            bool sw = !this->outBuf[this->buffer_switch].Reverse ? rload >= this->dd
                : rload < this->dd;
            bool tick = this->_switchTick.process(sw);
            if (tick) {
                this->buffer_switch.store(!this->buffer_switch);
                this->outBuf[this->buffer_switch].force_empty();
                
                //pitched output reverses just run whole buffer
                this->outBuf[this->buffer_switch].setReverse(reverse_detect);
               
                if (this->tick_count == 0) {
                    //only grab new state at switch, from held intermediates
                    detect_state(reverse_detect, this->inBuf.Reverse);
                    detect_state(freeze_detect, this->inBuf.Freeze);
                    this->inBuf.setReverse(reverse_detect, reverse_loop);
                    this->inBuf.setFreeze(freeze_detect, freeze_loop);

                    for (int d = 0; d < N_CHAN; ++d) {
                        this->delayinSamples[d] = this->fractionaldelay[d];
                    }
                    //This is My Fix for Runaway ReadHead at unequal pitch
                    // reverse and freeze loop on their own so dont do it then
                    if (!this->inBuf.Reverse && !this->inBuf.Freeze) {
                        //check how much pitch has shifted read head
                        int wh = this->inBuf._Whead.load() % this->inBuf.SI;
                        int rh = this->inBuf._Rhead.load() % this->inBuf.SI;
                        int dist = get_wrapped_distance(wh, rh, this->inBuf.SI);
                        if (dist >= pitch_gap || this->pitch_at_zero()) {
                            this->inBuf.force_empty();
                        }
                    }
                }
                this->tick_count = (this->tick_count + 1) % this->max_ticks;
            }
        }

        //*****MAIN PROVIDED CALLS*****

        //playback speed as v/oct
        void setPitch(T voct) {
            this->outBuf[0].setPitch(voct);
            this->outBuf[1].setPitch(voct);
        }
        //delaytime given in fractional samples
        //samples must be array of N_CHAN size
        //void setDelay(T* samples) in base class

        void setReverse(bool rev, float loopgap) {
            reverse_detect = rev;
            reverse_loop = loopgap; 
        }
        //u can give me a fractional loopsize but i dont care about it
        void setFreeze(bool froze, T loopsize) {
            freeze_detect = froze;
            freeze_loop = loopsize;
        }

        //call after pushInput(exists in base class)
        void BlockProcess() override {

            switch_buffers();
            
            if (this->outBuf[this->buffer_switch].is_empty()) {
                this->pass_block();              
                emptycatch = true;
            }
            else {
                emptycatch = false;
            }
        }
    };

    //multi-channel/muti-delay simple lerping delay line. feedback must be supplied with Push along with input
    // all channels write at once but can write unrelated things and can pulll from different times
    //S MUST BE POWER OF 2
    //even if you are using Frames, send their type here, not themself
    template <typename T = float, size_t S = 16384, int CHAN = 4>
    struct N_Channel_Lerp_DelayLine {
    private:
        const size_t SW = S - 1; //bitwise & wrap
        std::array<FrameStereo<T, CHAN>, S> Buffer;
        std::atomic<size_t> wh;
        const FrameStereo<T, CHAN> blank = FrameStereo<T, CHAN>(T(0));

        void write_incr() {
            wh.store((wh.load() + 1) & SW);
        }
    public:
        

        std::array<T, CHAN> d_fracs;
        std::array<int, CHAN> d_samps;
        FrameStereo<T, CHAN> channel_out;
        T Out_Sum;


        N_Channel_Lerp_DelayLine() {
            this->clear();
        }
        //individual delays wrapped in array
        void Set_Delays(T d[CHAN]) {
            for (int t = 0; t < CHAN; ++t) {
                d_samps[t] = static_cast<int>(d[t]);
                d_fracs[t] = d[t] - d_samps[t];
            }
        }
        //global delay
        void Set_Delays(T d) {
            int ds = static_cast<int>(d);
            T df = d - ds;
            for (int t = 0; t < CHAN; ++t) {
                d_samps[t] = ds;
                d_fracs[t] = df;
            }
        }
        //if you run any Push more than once per sample
        // //you are bad and you should feel bad
        // 
        //do it single channel anyway
        void Push(T in) {
            this->Buffer[wh.load() & SW] = FrameStereo<T,CHAN>(in);
            write_incr();
        }
        //if you arent working natively with FrameStereo's
        void Push(T in[CHAN]) {
            this->Buffer[wh.load() & SW] = FrameStereo<T, CHAN>(in);
            write_incr();
        }
        //use the same stuff it uses
        void Push(FrameStereo<T, CHAN> in) {
            this->Buffer[wh.load() & SW] = in;
            write_incr();
        }
        //pull buffer from any time in the past by fractional sample(ignores set delay times)
        //use instead of process()
        T Pull_Tap_Index(T ind, int ch) {
            int ds = static_cast<int>(ind);
            T df = ind - ds;
            ds = rack::math::clamp(ds, 0, SW);
            int ui = wh.load() - ds;
            if (ui < 0) ui += S;
            int ni = ui - 1;
            if (ni < 0) ni += S;
            T tap = base_crossfade(Buffer[ui][ch], Buffer[ni][ch], df);
            return tap;
        }

        void process() {
            Out_Sum = T(0);
            for (int t = 0; t < CHAN; ++t) {
                int di = rack::math::clamp(d_samps[t], 0, SW);
                int ui = wh.load() - di;
                if (ui < 0) ui += S;
                size_t i = static_cast<size_t>(ui);
                int ni = i - 1;
                if (ni < 0) ni += S;
                FrameStereo<T,CHAN> one_tap = base_crossfade(Buffer[i], Buffer[ni], d_fracs[t]);
                channel_out[t] = one_tap[t];//tap takes snapshot of all channels at i, pick the one to collate
                Out_Sum += one_tap[t];
            }
        }
        //send to array of CHAN size
        void Pull_Taps(T* ret) {
            for (int i = 0; i < CHAN; ++i) {
                ret[i] = channel_out[i];
            }
        }

        void Pull_Taps(FrameStereo<T, CHAN>* ret) {
            *ret = channel_out;
        }
        FrameStereo<T, CHAN> Pull_Taps_Indexed(float ind) {
            int dex = static_cast<int>(ind);
            float frc = ind - dex;
            int i = (dex > int(SW)) ? dex - S : dex;
            i = wh.load() - i;
            i = (i < 0) ? i + S : i;
            int ni = i - 1;
            if (ni < 0) ni += S;
            FrameStereo<T, CHAN> one_tap = base_crossfade(Buffer[i], Buffer[ni], frc);
            return one_tap;
        }
        T pull_tap_stat(float ind, int c) {
            int dex = static_cast<int>(ind);
            float frc = ind - dex;
            int i = (dex > int(SW)) ? dex - S : dex;
            i = wh.load() - i;
            i = (i < 0) ? i + S : i;
            int ni = i - 1;
            if (ni < 0) ni += S;
            T tap = base_crossfade(Buffer[i][c], Buffer[ni][c], frc);
            return tap;
        }
        T Pull_Sum() {
            return Out_Sum;
        }

        void clear() {
            wh.store(0);
            Buffer.fill(T(0));
            channel_out = blank;
            Out_Sum = T(0);
        }
    };

    //******//
    // Simple Interpolating Delay Line based things, including a kind of AllPass
    // for Multiple Taps or Multiple Channels , which are different things
    //******//


    //simple in/out interpolating delay line. feedback must be supplied with Push along with input
    //S MUST BE POWER OF 2
    template <typename T = float, size_t S = 16384, int TAPS = 4>
    struct N_Tap_Lerp_DelayLine {
        const size_t SW = S - 1; //bitwise & wrap
        std::array<T, S> Buffer;
        std::array<T, TAPS> taps;
        std::array<T, TAPS> d_fracs;
        std::array<int, TAPS> d_samps;
        T Out_Sum;
        std::atomic<size_t> wh;
        N_Tap_Lerp_DelayLine() {
            clear();
        }
        void write_incr() {
            wh.store((wh.load() + 1) & SW);
        }
        //delays in fractional samples
        void Set_Delays(float d[TAPS]) {
            for (int t = 0; t < TAPS; ++t) {
                d_samps[t] = static_cast<int>(d[t]);
                d_fracs[t] = d[t] - d_samps[t];
            }
        }
        void Push(T in) {
            this->Buffer[wh.load()] = in;
            write_incr();
        }

        //pull buffer from any time in the past by fractional sample(ignores set delay times)
        //use instead of honestly everything else, and its just an index buffer really
        T Pull_Tap_Index(float ind) {
            int ds = static_cast<int>(ind);
            T df = ind - ds;
            ds = rack::math::clamp(ds, 0, SW);
            int ui = wh.load() - ds;
            if (ui < 0) ui += S;
            int ni = ui - 1;
            if (ni < 0) ni += S;
            T tap = base_crossfade(Buffer[ui], Buffer[ni], df);
            return tap;
        }

        void process() {
            Out_Sum = T(0);
            for (int t = 0; t < TAPS; ++t) {
                int di = rack::math::clamp(d_samps[t], 0, SW);
                int ui = wh.load() - di;
                if (ui < 0) ui += S;
                size_t i = static_cast<size_t>(ui);
                int ni = i - 1;
                if (ni < 0) ni += S;
                T tap = base_crossfade(Buffer[i], Buffer[ni], d_fracs[t]);
                this->taps[t] = tap;
                Out_Sum += tap;
            }
        }
        //places taps in lanes(rt)
        void Pull_Taps(T* rt) {
            for (int t = 0; t < TAPS; ++t) {
                rt[t] = taps[t];
            }
        }
        T pull_tap_stat(float ind) {
            int dex = static_cast<int>(ind);
            float frc = ind - dex;
            int i = (dex > int(SW)) ? dex - S : dex;
            i = wh.load() - i;
            i = (i < 0) ? i + S : i;
            int ni = i - 1;
            if (ni < 0) ni += S;
            T tap = base_crossfade(Buffer[i], Buffer[ni], frc);
            return tap;
        }
        T Pull_Sum() {
            return Out_Sum;
        }

        void clear() {
            wh.store(0);
            Buffer.fill(T(0));
            taps.fill(T(0));
            Out_Sum = T(0);
        }
    };

    //S MUST BE POWER OF 2
    template <typename T = float, size_t S = 8192, int CHAN = 4>
    struct N_Channel_AllPass {
        N_Channel_Lerp_DelayLine<T, S, CHAN> _line;
        FrameStereo<T, CHAN> signal;
        FrameStereo<T, CHAN> lineout;
        FrameStereo<T, CHAN> line_taps;
        FrameStereo<T, CHAN> feed_in;
        FrameStereo<T, CHAN> feed_thru;
        T ff;
        T fb;

        N_Channel_AllPass() {
            clear();
        }
        //in samples, max S
        void Set_Delays(T ds[CHAN]) {
            _line.Set_Delays(ds);
        }
        //lordy dont go over 1.f, but can be negative
        void Set_Feed_Gain(T f) {
            ff = -f;
            fb = f;
        }
        //if ffwd is not -(fbck) this wont be an allpass response but still
        void Set_Feed_Gains(T ffwd, T fbck) {
            ff = ffwd;
            fb = fbck;
        }
        //global signal
        void Push(T in) {
            signal = FrameStereo<T, CHAN>(in);
        }
        //array signal
        void Push(T in[CHAN]) {
            signal = FrameStereo<T, CHAN>(in);
        }
        //native frames
        void Push(FrameStereo<T, CHAN>in) {
            signal = in;
        }
        inline void process() {
            feed_in = signal + (feed_thru * fb);
            lineout = feed_thru + feed_in * ff;
            _line.Push(feed_in);
            _line.process();
            _line.Pull_Taps(&feed_thru);
            //line_taps = lineout;
        }
        T Pull_Sum() {
            return T(lineout) / T(CHAN);
        }
        //for frames
        void Pull_Taps(FrameStereo<T, CHAN>* ret) {
            *ret = lineout;
        }
        //to array of CHAN size
        void Pull_Taps(T* ret) {
            for (int i = 0; i < CHAN; ++i) {
                ret[i] = lineout[i];
            }
            
        }
        T pull_tap_stat(float ind, int c = 0) {
            return _line.pull_tap_stat(ind, c);
        }
        void clear() {
            _line.clear();
            signal = T(0);
            feed_in = T(0);
            feed_thru = T(0);
            lineout = T(0);
            ff = T(0);
            fb = T(0);
        }
    };

    //S MUST BE POWER OF 2
    template <typename T = float, size_t S = 8192, int TAPS = 4>
    struct N_Tap_AllPass {
        N_Tap_Lerp_DelayLine<T, S, TAPS> _line;
        T signal;
        T lineout;
        std::array<T, TAPS> line_taps;
        T feed_in;
        T feed_thru;
        T ff;
        T fb;
        
        N_Tap_AllPass() {
            clear();
        }
        //in samples, max S
        void Set_Delays(T ds[TAPS]) {
            _line.Set_Delays(ds);
        }
        //lordy dont go over 1.f, but can be negative
        void Set_Feed_Gain(T f) {
            ff = -f;
            fb = f;
        }
        //if ffwd is not -(fbck) this wont be an allpass response but still
        void Set_Feed_Gains(T ffwd, T fbck) {
            ff = ffwd;
            fb = fbck;
        }
        void Push(T in) {
            signal = in;
        }
        inline void process() {
            feed_in = signal + (feed_thru * fb);
            lineout = feed_thru + feed_in * ff;
            _line.Push(feed_in);
            _line.process();
            feed_thru = _line.Pull_Sum() / (T)TAPS;
            _line.Pull_Taps(&line_taps[0]);
        }
        T Pull_Sum() {
            return lineout;
        }
        //to array of TAPS size
        void Pull_Taps(T* ret) {
            for (int i = 0; i < TAPS; ++i) {
                ret[i] = line_taps[i] + feed_in * ff;
            }
        }
        T pull_tap_stat(float ind) {
            return _line.pull_tap_stat(ind);
        }
        void clear() {
            _line.clear();
            signal = T(0);
            feed_in = T(0);
            feed_thru = T(0);
            lineout = T(0);
            ff = T(0);
            fb = T(0);
        }
    };





    //fixed sample delay, D is delay time in samples
    template<typename T = float, size_t D = 100>
    struct FixedDelayLine {
        T Buf[D];
        std::atomic<size_t> wh;
        FixedDelayLine() {
            std::memset(Buf, 0, sizeof(T) * D);
            wh = 0;
        }
        T process(T in) {
            //this simply makes output follow all the way behind input via wrapping
            size_t del = (wh + (D - 1)) % D;
            Buf[del] = in;
            T out = Buf[wh % D];
            ++wh;
            return out;
        }
    };




}
}

