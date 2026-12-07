#pragma once
#include <atomic>
#include <complex>
#include <cmath>
using namespace LydD::Buffers;
namespace LydD {

namespace Filter {
	static const float SQRT_2 = 1.4142135623721f;
	//real lazy but itll remove anything above nyquist
	template <typename T = float>
	inline T lazyAlias(T in, T lastin) {
		return (lastin + in) * 0.5;
	}
		
	//racks slew limiter that allows my custom types and also converts from ms/v which i find more intuitive
	template<typename T = float, typename P = T>
	struct Slew_Limiter {
		T slew = 0.f;
		P rise_step = 0.f;
		P fall_step = 0.f;

		void reset() {
			slew = 0.f;
		}
		//lag time in ms/v for rising and falling portions of wave, and sampletime(1/samplerate)
		//1000ms == 1v/s, 100ms == 10v/s 10ms == 100v/s
		void Set_Slew_Time(P rise, P fall, float st) {

			this->rise_step = (1.f / (rise / 1000.f)) * st;
			this->fall_step = (1.f / (fall / 1000.f)) * st;
		}
		T process(T in) {
			slew = LydD::clamp(in, slew - fall_step, slew + rise_step);
			return slew;
		}
	};

	//Racks IIR filter done up to use Frames and such
	//T being data type e.g. float_4, doubleetc.
	//N_C number of channels -- T should not be the Frames, they are made internally
	//P parameter type (e.g. float pars for float_4 data)
	template<int B_ORDER, int A_ORDER, typename T = float, int N_C = 2, typename P = T>
	struct Multi_Channel_IIR_Filter {
		/** transfer function numerator coefficients: b_0, b_1, etc.
		*/
		P b[B_ORDER] = {};
		/** transfer function denominator coefficients: a_1, a_2, etc.
		a_0 is fixed to 1 and omitted from the `a` array, so its indices are shifted down by 1.
		*/
		P a[A_ORDER - 1] = {};
		/** input state
		x[0] = x_{n-1}
		x[1] = x_{n-2}
		etc.
		*/
		FrameStereo<T, N_C> x[B_ORDER - 1];
		/** output state */
		FrameStereo<T, N_C>  y[A_ORDER - 1];

		Multi_Channel_IIR_Filter() {
			reset();
		}

		void reset() {
			for (int i = 1; i < B_ORDER; i++) {
				x[i - 1] = 0.f;
			}
			for (int i = 1; i < A_ORDER; i++) {
				y[i - 1] = 0.f;
			}
		}

		void copyCoefficients(Multi_Channel_IIR_Filter<B_ORDER, A_ORDER, T, N_C, P>* o) {
			for (int i = 1; i < B_ORDER; i++) {
				this->x[i - 1] = o->x[i - 1];
			}
			for (int i = 1; i < A_ORDER; i++) {
				this->y[i - 1] = o->y[i - 1];
			}
		}

		void setCoefficients(const P* b, const P* a) {
			for (int i = 0; i < B_ORDER; i++) {
				this->b[i] = b[i];
			}
			for (int i = 1; i < A_ORDER; i++) {
				this->a[i - 1] = a[i - 1];
			}
		}

		FrameStereo<T, N_C>  process(FrameStereo<T, N_C>  in) {
			FrameStereo<T, N_C>  out(0.f);
			// Add x state
			if (0 < B_ORDER) {
				out = b[0] * in;
			}
			for (int i = 1; i < B_ORDER; i++) {
				out += b[i] * x[i - 1];
			}
			// Subtract y state
			for (int i = 1; i < A_ORDER; i++) {
				out -= a[i - 1] * y[i - 1];
			}
			// Shift x state
			for (int i = B_ORDER - 1; i >= 2; i--) {
				x[i - 1] = x[i - 2];
			}
			x[0] = in;
			// Shift y state
			for (int i = A_ORDER - 1; i >= 2; i--) {
				y[i - 1] = y[i - 2];
			}
			y[0] = out;
			return out;
		}
		//cant get transfer function etc for multichannel right now
		//so send this one channel that honestly should be of the same type at that point as parameters
		/** Computes the complex transfer function $H(s)$ at a particular frequency
	s: normalized angular frequency equal to $2 \pi f / f_{sr}$ ($\pi$ is the Nyquist frequency)
	*/
		std::complex<T> getTransferFunction(T s) {
			// Compute sum(a_k z^-k) / sum(b_k z^-k) where z = e^(i s)
			std::complex<T> bSum(b[0], 0);
			std::complex<T> aSum(1, 0);
			for (int i = 1; i < std::max(B_ORDER, A_ORDER); i++) {
				T p = -i * s;
				std::complex<T> z(rack::simd::cos(p), rack::simd::sin(p));
				if (i < B_ORDER)
					bSum += b[i] * z;
				if (i < A_ORDER)
					aSum += a[i - 1] * z;
			}
			return bSum / aSum;
		}

		T getFrequencyResponse(T f) {
			return rack::simd::abs(getTransferFunction(_2_PI * f));
		}

		T getFrequencyPhase(T f) {
			return rack::simd::arg(getTransferFunction(_2_PI * f));
		}
	};
	//make biquad type set at compile time
	//destroys swtich branching
	enum class BiQuad_Types {
		LOWPASS_1POLE,
		HIGHPASS_1POLE,
		LOWPASS,
		HIGHPASS,
		LOWSHELF,
		HIGHSHELF,
		BANDPASS,
		PEAK,
		NOTCH,
		NUM_TYPES
	};
	//racks BiQuad also done up for multichannel
	template<typename T = float, int N_C = 2, BiQuad_Types TYPE = BiQuad_Types::LOWPASS, typename P = T>
	struct Multi_Channel_BiQuad_Filter : Multi_Channel_IIR_Filter<3, 3, T, N_C, P> {

		Multi_Channel_BiQuad_Filter() {
			setParameters(0.f, 0.f, 1.f, TYPE);
		}

		/** Calculates and sets the biquad transfer function coefficients.
		f: normalized frequency (cutoff frequency / sample rate), must be less than 0.5
		Q: quality factor
		V: gain
		*/
		//still allows to change type, but if left unfilled should remove switching
		void setParameters(P f, P Q, P V, BiQuad_Types type = TYPE) {
			P K = tanapp(_PI * f);
			switch (type) {
			case BiQuad_Types::LOWPASS_1POLE: {
				this->a[0] = -exp(-_2_PI * f);
				this->a[1] = 0.f;
				this->b[0] = 1.f + this->a[0];
				this->b[1] = 0.f;
				this->b[2] = 0.f;
			} break;

			case BiQuad_Types::HIGHPASS_1POLE: {
				this->a[0] = exp(-_2_PI * (0.5f - f));
				this->a[1] = 0.f;
				this->b[0] = 1.f - this->a[0];
				this->b[1] = 0.f;
				this->b[2] = 0.f;
			} break;

			case BiQuad_Types::LOWPASS: {
				P norm = 1.f / (1.f + K / Q + K * K);
				this->b[0] = K * K * norm;
				this->b[1] = 2.f * this->b[0];
				this->b[2] = this->b[0];
				this->a[0] = 2.f * (K * K - 1.f) * norm;
				this->a[1] = (1.f - K / Q + K * K) * norm;
			} break;

			case BiQuad_Types::HIGHPASS: {
				P norm = 1.f / (1.f + K / Q + K * K);
				this->b[0] = norm;
				this->b[1] = -2.f * this->b[0];
				this->b[2] = this->b[0];
				this->a[0] = 2.f * (K * K - 1.f) * norm;
				this->a[1] = (1.f - K / Q + K * K) * norm;

			} break;

			case BiQuad_Types::LOWSHELF: {
				P sqrtV = sqrt(V);
				P side = V >= 1.f;
				P norm = ifelse(side, 1.f / (1.f + SQRT_2 * K + K * K), 1.f / (1.f + SQRT_2 / sqrtV * K + K * K / V));
				this->b[0] = ifelse(side, (1.f + SQRT_2 * sqrtV * K + V * K * K) * norm, (1.f + SQRT_2 * K + K * K) * norm);
				this->b[1] = ifelse(side, 2.f * (V * K * K - 1.f) * norm, 2.f * (K * K - 1) * norm);
				this->b[2] = ifelse(side, (1.f - SQRT_2 * sqrtV * K + V * K * K) * norm, (1.f - SQRT_2 * K + K * K) * norm);
				this->a[0] = ifelse(side, 2.f * (K * K - 1.f) * norm, 2.f * (K * K / V - 1.f) * norm);
				this->a[1] = ifelse(side, (1.f - SQRT_2 * K + K * K) * norm, (1.f - SQRT_2 / sqrtV * K + K * K / V) * norm);
			} break;

			case BiQuad_Types::HIGHSHELF: {
				P sqrtV = sqrt(V);
				P side = V >= 1.f;
				P norm = ifelse(side, 1.f / (1.f + SQRT_2 * K + K * K), 1.f / (1.f / V + SQRT_2 / sqrtV * K + K * K));
				this->b[0] = ifelse(side, (V + SQRT_2 * sqrtV * K + K * K) * norm, (1.f + SQRT_2 * K + K * K) * norm);
				this->b[1] = ifelse(side, 2.f * (K * K - V) * norm, 2.f * (K * K - 1.f) * norm);
				this->b[2] = ifelse(side, (V - SQRT_2 * sqrtV * K + K * K) * norm, (1.f - SQRT_2 * K + K * K) * norm);
				this->a[0] = ifelse(side, 2.f * (K * K - 1.f) * norm, 2.f * (K * K - 1.f / V) * norm);
				this->a[1] = ifelse(side, (1.f - SQRT_2 * K + K * K) * norm, (1.f / V - SQRT_2 / sqrtV * K + K * K) * norm);
			} break;

			case BiQuad_Types::BANDPASS: {
				P norm = 1.f / (1.f + K / Q + K * K);
				this->b[0] = K / Q * norm;
				this->b[1] = 0.f;
				this->b[2] = -this->b[0];
				this->a[0] = 2.f * (K * K - 1.f) * norm;
				this->a[1] = (1.f - K / Q + K * K) * norm;
			} break;

			case BiQuad_Types::PEAK: {
				P side = V >= 1.f;
				P norm = ifelse(side, 1.f / (1.f + K / Q + K * K), 1.f / (1.f + K / Q / V + K * K));
				this->b[0] = ifelse(side, (1.f + K / Q * V + K * K) * norm, (1.f + K / Q + K * K) * norm);
				this->b[1] = ifelse(side, 2.f * (K * K - 1.f) * norm, 2.f * (K * K - 1.f) * norm);
				this->b[2] = ifelse(side, (1.f - K / Q * V + K * K) * norm, (1.f - K / Q + K * K) * norm);
				this->a[0] = ifelse(side, this->b[1], this->b[1]);
				this->a[1] = ifelse(side, (1.f - K / Q + K * K) * norm, (1.f - K / Q / V + K * K) * norm);
			} break;

			case BiQuad_Types::NOTCH: {
				P norm = 1.f / (1.f + K / Q + K * K);
				this->b[0] = (1.f + K * K) * norm;
				this->b[1] = 2.f * (K * K - 1.f) * norm;
				this->b[2] = this->b[0];
				this->a[0] = this->b[1];
				this->a[1] = (1.f - K / Q + K * K) * norm;
			} break;

			default: break;
			}
		}
	};




	//single ringbuffer allpass w/ a 'lowest' cutoff of S samples before it loops back on itself in time
	template <typename T = float, size_t S = 2048>
	struct AllPass1st {
		std::atomic<size_t> ind;
		T Buf[S];
		T blok[8];
		std::atomic<size_t> blkhd;
		float Foffset;
		float Gcoeff;
		void reset() {
			std::memset(Buf, 0.f, sizeof(T) * S);
			ind = 0;
			blkhd = 0;
		}
		AllPass1st() {
			this->reset();
		}
		void setCoeffs(float freq, float gain, float samplerate) {
			this->Gcoeff = gain;
			this->Foffset = FreqToSampleF(freq, samplerate);
		}
		void setCoeffsSample(float samples, float gain) {
			this->Gcoeff = gain;
			this->Foffset = samples;
		}
		//any nested allpass must have its Coeffs set independant
		inline T process(T in, AllPass1st* nest = nullptr) {
			size_t idx = wraparound(this->ind.load(), size_t(this->Foffset), S, true);
			T del = this->Buf[idx];  
			this->blok[blkhd % 8] = del;
			T inM = in - (del * this->Gcoeff);
			T out = /*cubicLerp(this->blok, (blkhd - 2) % 8, this->Foffset, 8)*/ del + (inM * this->Gcoeff); //lerp 4 output from 2 in the past to smooth time changes
			
			this->Buf[this->ind % S] = inM;
			this->Buf[idx] = 0;
			if (nest) this->Buf[this->ind % S] = nest->process(inM);
			++this->ind;
			++this->blkhd;
			return out;
		}
		
	};

	//2nd order difference equation allows for frequency and bandwidth
	template <typename T = float, typename P = T>
	struct AllPass2nd {

		T X[3];
		T Y[3];
		P d = 0.2;
		P c = 0.2;
		Slew_Limiter<P> c_slew;
		Slew_Limiter<P> d_slew;

		void reset() {
			for (int i = 0; i < 3; ++i) {
				X[i] = 0.f;
				Y[i] = 0.f;
			}

		}

		AllPass2nd() {
			this->reset();
			c_slew.Set_Slew_Time(P(2.8), P(2.8), P(1.f / 44100.f));
			d_slew.Set_Slew_Time(P(2.8), P(2.8), P(1.f / 44100.f));
			setCoeffs(P(1000), P(1000), P(44100));
		}

		//equations found at TheWolfSound
		//cutoff and band  given in Hz
		void setCoeffs(P cutoff, P band, float samplerate) {
			P tang = tanapp(_PI * band / samplerate);
			this->c = (tang - 1.f) / (tang + 1.f);
			this->d = -cos(_2_PI * cutoff / samplerate);
		}
		//copy only from another Allpass2nd		
		void copyCoeffs(AllPass2nd<T, P>* o) {
			this->c = o->c;
			this->d = o->d;
		}
		P get_c() {
			return this->c;
		}
		P get_d() {
			return this->d;
		}
		T process(T in) {
			P cc = c_slew.process(this->c);
			P dd = d_slew.process(this->d);
			this->X[0] = in;
			this->Y[0] = (-cc * X[0]) + (dd * (1.f - cc) * X[1]) + X[2]
				- (dd * (1.f - cc) * Y[1]) + (cc * Y[2]);

			X[2] = X[1];
			X[1] = X[0];
			Y[2] = Y[1];
			Y[1] = Y[0];

			return this->Y[0];
		}
		
	};



	//crossfading dj style filter(lp bottom half, hp top half)
	template <typename T = float, typename P = T>
	struct SFRCFilter {
		rack::dsp::TRCFilter<T> _low;
		rack::dsp::TRCFilter<T> _high;

		void reset() {
			_low.reset();
			_high.reset();
		}
		SFRCFilter() {
			this->reset();
		}
		void setCut(P f, float sr) {
			_low.setCutoffFreq(f / sr);
			_high.setCutoffFreq((f + 100.f) / sr);
		}

		T process(T in, P cf) {
			_low.process(in);
			_high.process(in);
			T out = base_crossfade(_low.lowpass(), _high.highpass(), cf);
			return out;
		}
	};

	//****//
	//Set of Simple one pole Filters
	//****//
	
	//can process frames as T, but P needs to be single value
	template<typename T = float, typename P = T>
	struct Simple_LP {
		P cutoff;
		P _beta;
		P _alpha;
		T _d;
		Simple_LP() {
			cutoff = 1000.f;
			clear();
		}
		void clear() {

			_d = 0.f;
		}
		void Set_Cutoff(P cut, float sr, LydD::Frequency_Types type = LydD::Frequency_Types::HZ) {
			float c = TypeToFrequencyConvert(cut, type, sr);
			P max_cut = sr * 0.5f;
			c = rack::math::clamp(c, P(0), max_cut);
			if (cutoff == c) return;
			cutoff = c;
			
			float st = 1.f / sr;
			_beta = std::expf(-_2_PI * cutoff * st);
			_alpha = 1.f - _beta;
		}
		T process(T in) {
			_d = _alpha * in + _d * _beta;
			T out = _d;
			return out;
		}
	};
	template<typename T = float, typename P = T>
	struct Simple_HP {
		P cutoff;
		P a[2]{ 0, 0 };
		P b = 0;
		T _x[2];
		T _y[2];
		
		Simple_HP() {
			cutoff = 20.f;
			clear();
		}
		void clear() {

			for (int i = 0; i < 2; ++i) {
				_x[i] = 0;
				_y[i] = 0;
			}
		}

		void Set_Cutoff(P cut, float sr, LydD::Frequency_Types type = LydD::Frequency_Types::HZ) {
			float c = TypeToFrequencyConvert(cut, type, sr);
			P max_cut = sr * 0.5f;
			c = rack::math::clamp(c, P(0), max_cut);
			if (cutoff == c) return;
			cutoff = c;
			float st = 1.f / sr;
			b = std::expf(-_2_PI * cutoff * st);
			a[0] = (1.0 + b) * 0.5f;
			a[1] = -a[0];
		}

		T process(T in) {
			_x[0] = in;
			_y[0] = a[0] * _x[0] + a[1] * _x[1] + b * _y[1];
			_y[1] = _y[0];
			_x[1] = _x[0];
			return _y[0];
		}
	};
	template<typename T = float, typename P = T>
	struct Simple_BP {
		Simple_LP<T, P> hi_cut;
		Simple_HP<T, P> lo_cut;
		P centre; 
		P band_width;
		P nyquist;
		P min_freq;

		Simple_BP() {
			band_width = (P)100;
			min_freq = (P)10;
			nyquist = (P)22000;
		}

		void clear() {
			hi_cut.clear();
			lo_cut.clear();
		}

		//center_freq amd span given in Hz
		void Set_Params(P center_freq, P span, float sr) {
			nyquist = sr * 0.5f;
			band_width = span;
			centre = center_freq;
			P hspan = band_width * 0.5f;
			P hi = rack::math::clamp(center_freq + hspan, min_freq, nyquist);
			P lo = rack::math::clamp(center_freq - hspan, min_freq, nyquist);
			hi_cut.Set_Cutoff(hi, sr);
			lo_cut.Set_Cutoff(lo, sr);
		}
		T process(T in) {
			T lops = hi_cut.process(in);
			T hips = lo_cut.process(lops);
			return hips;
		}
	};
	template<typename T = float, typename P = T>
	struct Simple_BR {
		Simple_LP<T, P> hi_cut;
		Simple_HP<T, P> lo_cut;
		P centre;
		P band_width;
		P nyquist;
		P min_freq;

		Simple_BR() {
			band_width = (P)100;
			min_freq = (P)10;
			nyquist = (P)22000;
		}

		void clear() {
			hi_cut.clear();
			lo_cut.clear();
		}

		//center_freq amd span given in Hz
		void Set_Params(P center_freq, P span, float sr) {
			nyquist = sr * 0.5f;
			band_width = span;
			centre = center_freq;
			P hspan = band_width * 0.5f;
			P hi = rack::math::clamp(center_freq - hspan, min_freq, nyquist);
			P lo = rack::math::clamp(center_freq + hspan, min_freq, nyquist);
			hi_cut.Set_Cutoff(hi, sr);
			lo_cut.Set_Cutoff(lo, sr);
		}
		T process(T in) {
			T lops = hi_cut.process(in);
			T hips = lo_cut.process(in);
			return lops + hips;
		}
	};

	//********* all below is for comb filters, kinda unused atm *********//
	//WARNING:: S must be a power of 2
	//for one-in/one-out style delays
	//double ring format allows you to pull blocks if you wish as long as they are less than S in size
	//without worrying about wrapping
	template<typename T = float, size_t S = 2048>
	struct BaseDoubleRing {
		const uint32_t M = S - 1;
		std::atomic<size_t> wh;
		std::atomic<size_t> rh;
		T* Buf;
		virtual void reset() {
			std::memset(this->Buf, 0, sizeof(T) * S * 2);
			this->wh.store(0);
			this->rh.store(0);
		}
		BaseDoubleRing() {
			Buf = new T[S * 2];
			this->reset();
		}
		virtual ~BaseDoubleRing() {
			delete[] Buf;
		}
		virtual void push(T in) {
			size_t ci = this->wh & M;
			this->Buf[ci] = in;
			this->Buf[(ci)+S] = in;
			this->wh.store(this->wh + 1);
		}
		inline virtual T pull() {
			size_t ri = this->rh & M;
			this->rh.store(this->rh + 1);
			return this->Buf[ri];
		}
	};

	template <typename T = float, size_t S = 2048>
	struct DelayCombBase: BaseDoubleRing<T, S> {
		using BA = BaseDoubleRing<T, S>;
		std::atomic<size_t> blkhd;
		T Dry;
		T* blok;
		T Freq;
		T FeedGain;
		int Inverting;
		void reset() override {
			this->blkhd = 0;
			std::memset(this->blok, 0, sizeof(T) * 8);
			this->Freq = 1;
			this->FeedGain = 0.1;
			this->Inverting = false;
			BA::reset();
		}
		DelayCombBase() {
			blok = new T[8];
			this->reset();
		}
		~DelayCombBase() {
			delete[] blok;
		}
		void setFreq(T f, LydD::Frequency_Types type, float sr) {
			this->Freq = FrequencyToSampleConvert(f, type, sr);
		}
		void setGain(T g) {
			this->FeedGain = g;
		}
		//inverting is a multiplier for branchless processing(this can/should be set on init)
		void inverting(bool v) {
			this->Inverting = v ? -1 : 1;
		}
		void push(T in) override {
			Dry = in;
			BA::push(in);
		}
		//pulling is left to subclasses, use 'blok' as a smoothing window if you like
	};

	template <typename T = float, size_t S = 2048>
	struct DelayCombPuller : DelayCombBase<T, S> {
		using DC = DelayCombBase<T, S>;
		using BA = BaseDoubleRing<T, S>;
		inline T pull() override {
			T fridx = BA::rh - DC::Freq;
			size_t idx = wraparound(BA::rh.load(), size_t(DC::Freq), S, true);
			DC::blok[DC::blkhd % 8] = BA::Buf[idx];
			T out = cubicLerp(DC::blok, (DC::blkhd - 2) % 8, fridx, 8);
			BA::rh.store(BA::rh + 1);
			DC::blkhd.store((DC::blkhd + 1) & 7);
			return out;
		}
	};
	
	using U = rack::simd::float_4;
	template<size_t S>
	struct DelayCombPuller<U, S> : DelayCombBase<U, S> {
		using DC = DelayCombBase<U, S>;
		using BA = BaseDoubleRing<U, S>;
		inline U pull() override {
			U ci = (float)BA::rh - DC::Freq;
			U _idx = wraparound(U{ BA::rh }, U{ DC::Freq }, U{ S }, true);// rack::simd::floor(wraparound((ci)-this->Freq, (T)S));
			size_t idx0 = static_cast<size_t>(_idx[0]); //grab each index from indpendent delay times
			size_t idx1 = static_cast<size_t>(_idx[1]);
			size_t idx2 = static_cast<size_t>(_idx[2]);
			size_t idx3 = static_cast<size_t>(_idx[3]);
			U lns = U{ BA::Buf[idx0][0], BA::Buf[idx1][1], BA::Buf[idx2][2], BA::Buf[idx3][3] };
			DC::blok[DC::blkhd % 8] = lns;
			U out = cubicLerp(DC::blok, (DC::blkhd - 2) % 8, DC::Freq, 8);
			BA::rh.store(BA::rh + 1);
			DC::blkhd.store((DC::blkhd + 1) & 7);
			return out;
		}
	};

	template <typename T = float, size_t S = 2048>
	struct DelayComb : DelayCombPuller<T, S> {
		using DP = DelayCombPuller<T, S>;
		using DC = DelayCombBase<T, S>;
		using BA = BaseDoubleRing<T, S>;
		DelayComb() {}
		~DelayComb() {}

		void setPars(T freq, T FB, float sr, LydD::Frequency_Types freqtype = LydD::Frequency_Types::SAMPLES, bool neg = false) {
			DC::setGain(FB);
			DC::setFreq(freq, freqtype, sr);
			DC::inverting(neg);
		}
		inline T process(T in) {
			T wet = DP::pull();
			T pus = DC::Inverting * (in + (wet * DC::FeedGain));
			DC::push(pus);
			return wet;
		}
	};


	template <typename T = float, size_t S = 2048>
	struct FFPuller : DelayCombBase<T, S>{
		using DC = DelayCombBase<T, S>;
		using BA = BaseDoubleRing<T, S>;
		FFPuller() {}
		~FFPuller() {}
		inline T pull() override {
			T fridx = BA::rh - DC::Freq;
			size_t idx = wraparound(int(BA::rh), int(DC::Freq), int(S), true);
			DC::blok[DC::blkhd] = BA::Buf[idx];
			T delsm = cubicLerp(DC::blok, (DC::blkhd), fridx, 8);
			T out = (DC::Dry) + (DC::Inverting * (delsm * DC::FeedGain));
			BA::rh.store(BA::rh + 1);
			DC::blkhd.store((DC::blkhd + 1) & 7);
			return out;
		}
	};
	//if T for FFComb is float_4 use this process instead
	//S MUST BE POWER OF 2//
	using U = rack::simd::float_4;
	template<size_t S>
	struct FFPuller<U, S> : DelayCombBase<U,S> {
		using DC = DelayCombBase<U, S>;
		using BA = BaseDoubleRing<U, S>;
		FFPuller() {}
		~FFPuller() {}
		inline U pull() override {
			//U ci = (float)BA::rh - DC::Freq;
			U _idx = wraparound(U{ static_cast<float>(BA::rh.load())}, U{DC::Freq}, U{S}, true);// rack::simd::floor(wraparound((ci)-this->Freq, (T)S));
			size_t idx0 = static_cast<size_t>(_idx[0]); //grab each index from indpendent delay times
			size_t idx1 = static_cast<size_t>(_idx[1]);
			size_t idx2 = static_cast<size_t>(_idx[2]);
			size_t idx3 = static_cast<size_t>(_idx[3]);

			U lns = U{ BA::Buf[idx0][0], BA::Buf[idx1][1], BA::Buf[idx2][2], BA::Buf[idx3][3] };
			DC::blok[DC::blkhd] = lns;
			U delsm = cubicLerp(DC::blok, (DC::blkhd), DC::Freq, 8);
			U out = (DC::Dry) + (DC::Inverting * (delsm * DC::FeedGain));
			BA::rh.store(BA::rh + 1);
			DC::blkhd.store((DC::blkhd + 1) & 7);
			return out;
		}
	};

	template <typename T = float, size_t S = 2048>
	struct FFComb : FFPuller<T, S> {
		using FP = FFPuller<T, S>;
		using DC = DelayCombBase<T, S>;
		using BA = BaseDoubleRing<T, S>;
		FFComb() {}
		~FFComb() {}
		void setPars(T freq, T FF, float sr, LydD::Frequency_Types freqtype = LydD::Frequency_Types::SAMPLES, bool neg = false) {
			DC::inverting(neg);
			DC::setFreq(freq, freqtype, sr);
			DC::setGain(FF);			
		}
		inline T process(T in) {
			DC::push(in);
			T out = FP::pull();
			return out;				
		}
		
	};
}
}
