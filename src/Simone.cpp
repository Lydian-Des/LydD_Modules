#include "plugin.hpp"

#define MODULE_NAME SimoneModule
#define PANEL "Simone_panel.svg"
#define HP 20

#define MAX_LINE 512
using namespace LydD;
//must be power of 2
template<size_t MAX = 128>
class Follow {
private:
    rack::simd::float_4 PointsX[MAX * 2];
    rack::simd::float_4 PointsY[MAX * 2];
    int write;

    rack::simd::float_4 eps{ 0.01f };
    rack::simd::float_4 one{ 1.f };
    rack::simd::float_4 zero{ 0.f };

public:
    Follow() {
        this->empty();
    }
    void empty() {
        std::memset(PointsX, 0, sizeof(rack::simd::float_4) * MAX * 2);
        std::memset(PointsY, 0, sizeof(rack::simd::float_4) * MAX * 2);
        write = 0;
    }
    int getWrite() {
        return this->write;
    }
    bool anybit(rack::simd::float_4 val) {
        __m128i int_val = _mm_castps_si128(val.v);
        return !_mm_testz_si128(int_val, int_val);
    }
    void buildPoints(rack::simd::float_4 X, rack::simd::float_4 Y) {
            PointsX[write] = X;
            PointsY[write] = Y;
            PointsX[write + MAX] = X;
            PointsY[write + MAX] = Y;
            //write backwards so copied array can read the line from head to tail
            write = wraparound(write, 1, int(MAX), true);
        
    }
    void PeekPoints(rack::simd::float_4* askX, rack::simd::float_4* askY) {
        std::memcpy(askX, &PointsX[write], sizeof(rack::simd::float_4) * MAX);
        std::memcpy(askY, &PointsY[write], sizeof(rack::simd::float_4) * MAX);
    }
};

struct PathEquate {
    rack::simd::float_4 xchange(float a, rack::simd::float_4 xprev, rack::simd::float_4 yprev, float wave) {
        rack::simd::float_4 dx;
        //for (int i = 0; i < 4; ++i) {
           dx.v = sse_mathfun_sin_ps((xprev.v * xprev.v) - (yprev.v * yprev.v) + a) * sse_mathfun_cos_ps((yprev.v * wave));
        //}
        return dx; // sin(xprev + (dx - yprev / dt));
    }
    rack::simd::float_4 ychange(float b, rack::simd::float_4 xprev, rack::simd::float_4 yprev, float wave) {
        rack::simd::float_4 dy;
        //for (int i = 0; i < 4; ++i) {
          dy.v = sse_mathfun_cos_ps(((2 * xprev.v * yprev.v) + b)) * -sse_mathfun_sin_ps((xprev.v * wave + _PI / 2.f));
        //}
        return dy;// cos(yprev + (dy - xprev / dt));
    }
    
};



struct SimoneModule : Module
{
    PathEquate Paths;
    Follow<MAX_LINE>* follow;
    Delay::FixedDelayLine<float, 64> FMPhaseSeparate;
    Filter::SFRCFilter<rack::simd::float_4> filty[2];
    rack::dsp::TRCFilter<rack::simd::float_4> dcRemoveX;
    rack::dsp::TRCFilter<rack::simd::float_4> dcRemoveY;
    rack::dsp::TRCFilter<rack::simd::float_4> clickRemoveX;
    rack::dsp::TRCFilter<rack::simd::float_4> clickRemoveY;

    
    rack::dsp::BooleanTrigger _speedchange;
    rack::dsp::BooleanTrigger _drawtick;

    enum ParamIds {
        SPEED_PARAM,
        FM_PARAM,
        FILTER_PARAM,
        POSITION1_PARAM,
        POSITION2_PARAM,
        POSITION3_PARAM,
        POSITION4_PARAM,
        WAVE_PARAM,
        T_RAD_PARAM,
        GAIN_ATTEN_PARAM,
        A_PARAM,
        B_PARAM,
        ITER1_PARAM,
        ITER2_PARAM,
        ITER3_PARAM,
        ITER4_PARAM,
        RANGE_BUTTON_PARAM,
        ENUMS(OFFSET_PARAMS, 3),
        NUM_PARAMS
    };
    enum InputIds {
        SPEED1_INPUT,
        SPEED2_INPUT,
        SPEED3_INPUT,
        SPEED4_INPUT,
        FM_INPUT,
        FM_KNOB_INPUT,
        FILTER_INPUT,
        POSITION1_INPUT,
        POSITION2_INPUT,
        POSITION3_INPUT,
        POSITION4_INPUT,
        WAVE_INPUT,
        T_RAD_INPUT,
        A_INPUT,
        B_INPUT,
        ITER1_INPUT,
        ITER2_INPUT,
        ITER3_INPUT,
        ITER4_INPUT,
        NUM_INPUTS
    };
    enum OutputIds {
        X_1_OUTPUT,
        Y_1_OUTPUT,
        X_2_OUTPUT,
        Y_2_OUTPUT,
        X_3_OUTPUT,
        Y_3_OUTPUT,
        X_4_OUTPUT,
        Y_4_OUTPUT,
        MIX_X_OUTPUT,
        MIX_Y_OUTPUT,
        NUM_OUTPUTS
    };
    enum LightIds {
        ENUMS(RANGE_LIGHTS, 3),
        NUM_LIGHTS
    };

    //panel variable holder
    #include "Theme/PanelVars.h"

    SimoneModule() {
        config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, NUM_LIGHTS);
        configParam(SPEED_PARAM, -4.f, 4.f, 0.f, "Speed");
        configParam(FM_PARAM, -1.f, 1.f, 0.f, "Phase Replace");
        configParam(FILTER_PARAM, -1.f, 1.f, 0.f, "LP/HP");
        configParam(POSITION1_PARAM, -1.5, 1.5, 0.0f, "Pos1");
        configParam(POSITION2_PARAM, -1.5, 1.5, 0.0f, "Pos2");
        configParam(POSITION3_PARAM, -1.5, 1.5, 0.0f, "Pos3");
        configParam(POSITION4_PARAM, -1.5, 1.5, 0.0f, "Pos4");
        configParam(WAVE_PARAM, -2.f, 2.f, 0.f, "Wave");
        configParam(T_RAD_PARAM, 0.f, 1.5f, 0.5f, "Gain");
        configParam(GAIN_ATTEN_PARAM, -1.f, 1.f, 0.f, "Gain Atternuverter");
        configParam(A_PARAM, -_PI, _PI, 0.f, "Alpha");
        configParam(B_PARAM, -_PI, _PI, 0.f, "Beta");
        configParam(ITER1_PARAM, 0.f, 5.f, 1.f, "Pull1");
        configParam(ITER2_PARAM, 0.f, 5.f, 1.f, "Pull2");
        configParam(ITER3_PARAM, 0.f, 5.f, 1.f, "Pull3");
        configParam(ITER4_PARAM, 0.f, 5.f, 1.f, "Pull4");
        configParam(RANGE_BUTTON_PARAM, 0.f, 1.f, 0.f, "Range");
        for (int i = 0; i < 3; ++i) {
            configParam(OFFSET_PARAMS + i, -12.f, 12.f, 0.f, "offset");
        }

        configInput(SPEED1_INPUT, "Speed - 1");
        configInput(SPEED2_INPUT, "Speed - 2");
        configInput(SPEED3_INPUT, "Speed - 3");
        configInput(SPEED4_INPUT, "Speed - 4");
        configInput(FM_INPUT, "Phase Replace");
        configInput(FM_KNOB_INPUT, "Replace Amount");
        configInput(FILTER_INPUT, "LP/HP");
        configInput(POSITION1_INPUT, "Position -1");
        configInput(POSITION2_INPUT, "Position -2");
        configInput(POSITION3_INPUT, "Position -3");
        configInput(POSITION4_INPUT, "Position -4");
        configInput(WAVE_INPUT, "Wave");
        configInput(T_RAD_INPUT, "Gain");
        configInput(A_INPUT, "Alpha");
        configInput(B_INPUT, "Beta");
        configInput(ITER1_INPUT, "Pull - 1");
        configInput(ITER2_INPUT, "Pull - 2");
        configInput(ITER3_INPUT, "Pull - 3");
        configInput(ITER4_INPUT, "Pull - 4");

        configOutput(X_1_OUTPUT, "X - 1");
        configOutput(X_2_OUTPUT, "X - 2");
        configOutput(X_3_OUTPUT, "X - 3");
        configOutput(X_4_OUTPUT, "X - 4");
        configOutput(Y_1_OUTPUT, "Y - 1");
        configOutput(Y_2_OUTPUT, "Y - 2");
        configOutput(Y_3_OUTPUT, "Y - 3");
        configOutput(Y_4_OUTPUT, "Y - 4");
        configOutput(MIX_X_OUTPUT, "Mix - X");
        configOutput(MIX_Y_OUTPUT, "Mix - Y");

        follow = new(Follow<MAX_LINE>);

        #include "Theme/setDefaultInit.h"
    }

    ~SimoneModule() {
        if (follow) {
            delete follow;
        }
    }
   


    int loopCounter = 0;
    bool dirty;

    float range = 2.04375;
    int rangetype = 2;
    bool setRange = 0;
    int lastrange = rangetype;

    int maxsize = 8;
    float apar = 0.f;
    float a = 0.f;
    float bpar = 0.f;
    float b = 0.f;
    float wavepar = 0.f;
    float wave = 0.f;
    float rad = 0.5;
    float radatten = 0.f;
    float Tradius = 0.5;
    float cutoff = 0;
    bool isinA = false;
    bool isinB = false;
    bool isinWAVE = false;
    bool isinRAD = false;
    bool isinIT1 = false;
    bool isinIT2 = false;
    bool isinIT3 = false;
    bool isinIT4 = false;
    bool isinPOS1 = false;
    bool isinPOS2 = false;
    bool isinPOS3 = false;
    bool isinPOS4 = false;
    bool isinFM = false;
    bool isinFMamt = false;
    bool isinPM = false;
    bool isinSpeed1 = false;
    bool isinSpeed2 = false;
    bool isinSpeed3 = false;
    bool isinSpeed4 = false;


    rack::simd::float_4 DT{ 0.f };
    rack::simd::float_4 timePitch{ 0.f };
    
    rack::simd::float_4 Xs{ 0.f };
    rack::simd::float_4 Ys{ 0.f };
    rack::simd::float_4 PlacePar{ 0.f };
    rack::simd::float_4 PlaceparamY{ 0.f };
    rack::simd::float_4 PlaceInX{ 0.f };
    rack::simd::float_4 PlaceInY{ 0.f };
    rack::simd::float_4 PositionX{ 0.f };
    rack::simd::float_4 PositionY{ 0.f };
    rack::simd::float_4 PlaceX{ 0.f };
    rack::simd::float_4 PlaceY{ 0.f };    
    rack::simd::float_4 Xouts{ 0.f };
    rack::simd::float_4 Youts{ 0.f };
 
    std::vector<float> CurrentPar;
    std::vector<float> CurrentIn;
    rack::simd::float_4 Current;


    void process(const ProcessArgs& args) override {

      
        if (loopCounter % 64 == 0) {
            
            checkInputs(args);

        }
        if (loopCounter % 16 == 0) {
            buildParams(args);
            
        }

        generateOutput(args);
        sendToDraw(args);
        loopCounter++;
        if (loopCounter % 2520 == 0) {
            dirty = true;
            loopCounter = 0;
        }
    }

    void sendToDraw(const ProcessArgs& args) {
        int phaseint = int(DT[0]);
        float phasefrac = DT[0] - phaseint;
        int tick = phasefrac * 40;
        if (_drawtick.process(tick % 2 == 0)) {
            follow->buildPoints(Xouts, Youts);
        }
    }

    void checkInputs(const ProcessArgs& args) {
        for (int o = X_1_OUTPUT; o != NUM_OUTPUTS; ++o) {
            outputs[o].setChannels(1);
        }

        isinWAVE = inputs[WAVE_INPUT].isConnected();
        isinRAD = inputs[T_RAD_INPUT].isConnected();
        isinA = inputs[A_INPUT].isConnected();
        isinB = inputs[B_INPUT].isConnected();
        isinIT1 = inputs[ITER1_INPUT].isConnected();
        isinIT2 = inputs[ITER2_INPUT].isConnected();
        isinIT3 = inputs[ITER3_INPUT].isConnected();
        isinIT4 = inputs[ITER4_INPUT].isConnected();
        isinPOS1 = inputs[POSITION1_INPUT].isConnected();
        isinPOS2 = inputs[POSITION2_INPUT].isConnected();
        isinPOS3 = inputs[POSITION3_INPUT].isConnected();
        isinPOS4 = inputs[POSITION4_INPUT].isConnected();
        isinFM = inputs[FM_INPUT].isConnected();
        isinFMamt = inputs[FM_KNOB_INPUT].isConnected();
        isinPM = inputs[FILTER_INPUT].isConnected();
        isinSpeed1 = inputs[SPEED1_INPUT].isConnected();
        isinSpeed2 = inputs[SPEED2_INPUT].isConnected();
        isinSpeed3 = inputs[SPEED3_INPUT].isConnected();
        isinSpeed4 = inputs[SPEED4_INPUT].isConnected();
        dcRemoveX.setCutoffFreq(15.2f / args.sampleRate);
        dcRemoveY.setCutoffFreq(15.2f / args.sampleRate);
        clickRemoveX.setCutoffFreq(1110.2f / args.sampleRate);
        clickRemoveY.setCutoffFreq(1110.2f / args.sampleRate);

        lights[RANGE_LIGHTS + 0].setBrightness(rangetype == 0);
        lights[RANGE_LIGHTS + 1].setBrightness(rangetype == 1);
        lights[RANGE_LIGHTS + 2].setBrightness(rangetype == 2);
    }

   

    void buildParams(const ProcessArgs& args) {

        incrementButton(params[RANGE_BUTTON_PARAM].value, &setRange, 3, &rangetype);

        bool rangechange = _speedchange.process(rangetype != lastrange);
        if (rangechange) {
            follow->empty();
            lastrange = rangetype;
        }

        switch (rangetype) {
        case 0: {
            range = 0.0319336;
            paramQuantities[RANGE_BUTTON_PARAM]->name = "Torpid";
            break;
        }
        case 1: {
            range = 4.0875;
            paramQuantities[RANGE_BUTTON_PARAM]->name = "Waves";
            break;
        }
        case 2: {
            range = 130.8; //65.4;
            paramQuantities[RANGE_BUTTON_PARAM]->name = "Voice";
            break;
        }
        }
        //need 0 -> 1, 1 -> 2, & -1 -> 0.5
        
        float pitchoffset[3];
        /*float paroffset[3]{ (params[OFFSET_PARAMS + 0].value / 12.f),
                                (params[OFFSET_PARAMS + 1].value / 12.f),
                                (params[OFFSET_PARAMS + 2].value / 12.f) };*/
        for (int i = 0; i < 3; ++i) {
            pitchoffset[i] = exponlerp(0.5f, 2.f, -1.f, 1.f, params[OFFSET_PARAMS + i].value / 12.f);
        }
        float baseFreq = range;
        float basePitch = VoltToFreq(params[SPEED_PARAM].value, 0.f, baseFreq);
        float timePitch1 = (isinSpeed1) ? VoltToFreq(params[SPEED_PARAM].value + inputs[SPEED1_INPUT].getVoltage(0), 0.f, baseFreq) : basePitch;
        float timePitch2 = ((isinSpeed2) ? VoltToFreq(params[SPEED_PARAM].value + inputs[SPEED2_INPUT].getVoltage(0), 0.f, baseFreq) : timePitch1);
        float timePitch3 = ((isinSpeed3) ? VoltToFreq(params[SPEED_PARAM].value + inputs[SPEED3_INPUT].getVoltage(0), 0.f, baseFreq) : timePitch2);
        float timePitch4 = ((isinSpeed4) ? VoltToFreq(params[SPEED_PARAM].value + inputs[SPEED4_INPUT].getVoltage(0), 0.f, baseFreq) : timePitch3);
        timePitch2 *= pitchoffset[0];
        timePitch3 *= pitchoffset[1];
        timePitch4 *= pitchoffset[2];
        timePitch = rack::simd::float_4{ timePitch1, timePitch2, timePitch3, timePitch4 };

        wavepar = params[WAVE_PARAM].value; 
        rad = params[T_RAD_PARAM].value;
        radatten = params[GAIN_ATTEN_PARAM].value;
        

        apar = params[A_PARAM].value;
        bpar = params[B_PARAM].value;
        
        
        float Current1 = params[ITER1_PARAM].value;  
        float Current2 = params[ITER2_PARAM].value; 
        float Current3 = params[ITER3_PARAM].value;
        float Current4 = params[ITER4_PARAM].value; 
        CurrentPar = std::vector<float>{ Current1, Current2, Current3, Current4 };

        
        
        float place1 = params[POSITION1_PARAM].value; 
        float place2 = params[POSITION2_PARAM].value; 
        float place3 = params[POSITION3_PARAM].value; 
        float place4 = params[POSITION4_PARAM].value; 
        PlacePar = rack::simd::float_4{ place1, place2, place3, place4 };


        
        
    }

    void generateOutput(const ProcessArgs& args) {

        //try to get this audio insie the unit circle
        float fmpar = params[FM_PARAM].value;
        fmpar *= (isinFMamt) ? inputs[FM_KNOB_INPUT].getVoltage(0) / 5.f : 1.f;
        float fmsg = LydD::sgn(fmpar);
        rack::simd::float_4 fmpar4{ fmpar };
        float fm1 = (isinFM) ? (inputs[FM_INPUT].getVoltage(0) * fmpar) / 5.f : 0.f;
        float fm2 = FMPhaseSeparate.process(fm1);
        rack::simd::float_4 FM1{ fm1, -fm1, fm1, -fm1 };
        rack::simd::float_4 FM2{ fm2, -fm2, fm2, -fm2 };

        incrementPhase(timePitch, args.sampleRate, &DT, rack::simd::float_4(_2_PI));

            float ain = (isinA) ? lerp(-_PI, _PI, -5.f, 5.f, inputs[A_INPUT].getVoltage(0)) : 0.f;
            float bin = (isinB) ? lerp(-_PI, _PI, -5.f, 5.f, inputs[B_INPUT].getVoltage(0)) : 0.f;
            a = rack::math::clamp(apar + ain, -_2_PI, _2_PI);
            b = rack::math::clamp(bpar + bin, -_2_PI, _2_PI) - 1.9f; //specific offset so centering A and B gives a centered output

            float wavein = (isinWAVE) ? (lerp(-2.f, 2.f, -5.f, 5.f, inputs[WAVE_INPUT].getVoltage(0))) : 1.f;
            wave = rack::math::clamp((wavein * wavepar), -2.f, 2.f);

            float radin = (isinRAD) ? (abs(lerp(-1.5f, 1.5f, -5.f, 5.f, inputs[T_RAD_INPUT].getVoltage(0)))) : 1.f;
            Tradius = rack::math::clamp(rad + (radin * radatten), 0.f, 1.5f);

            float incut = params[FILTER_PARAM].value * (((isinPM) ? inputs[FILTER_INPUT].getVoltage(0) / 5.f : 1.f));
            incut = rack::math::clamp(incut, -1.f, 1.f);
            cutoff = (incut + 1.f) * 0.5f;

            float filcut = VoltToFreq(wave, 0.f, 220.f);
            filty[0].setCut(filcut, args.sampleRate);
            filty[1].setCut(filcut, args.sampleRate);

            //cascade normalize Position and Pull inputs
            float currentCasc1 = (isinIT1) ? abs(inputs[ITER1_INPUT].getVoltage(0) * 0.6f) : 1.f;
            float currentCasc2 = (isinIT2) ? abs(inputs[ITER2_INPUT].getVoltage(0) * 0.6f) : currentCasc1;
            float currentCasc3 = (isinIT3) ? abs(inputs[ITER3_INPUT].getVoltage(0) * 0.6f) : currentCasc2;
            float currentCasc4 = (isinIT4) ? abs(inputs[ITER4_INPUT].getVoltage(0) * 0.6f) : currentCasc3;
            float Incurrent1 = rack::math::clamp(CurrentPar[0] * (currentCasc1), 0.f, 6.8f);
            float Incurrent2 = rack::math::clamp(CurrentPar[1] * (currentCasc2), 0.f, 6.8f);
            float Incurrent3 = rack::math::clamp(CurrentPar[2] * (currentCasc3), 0.f, 6.8f);
            float Incurrent4 = rack::math::clamp(CurrentPar[3] * (currentCasc4), 0.f, 6.8f);
            Current = rack::simd::float_4{ Incurrent1 + 1.f, Incurrent2 + 1.f, Incurrent3 + 1.f, Incurrent4 + 1.f };

            float placeCasc1 = (isinPOS1) ? lerp(-1.5f, 1.5f, -5.f, 5.f, inputs[POSITION1_INPUT].getVoltage(0)) : 1.f;
            float placeCasc2 = (isinPOS2) ? lerp(-1.5f, 1.5f, -5.f, 5.f, inputs[POSITION2_INPUT].getVoltage(0)) : placeCasc1;
            float placeCasc3 = (isinPOS3) ? lerp(-1.5f, 1.5f, -5.f, 5.f, inputs[POSITION3_INPUT].getVoltage(0)) : placeCasc2;
            float placeCasc4 = (isinPOS4) ? lerp(-1.5f, 1.5f, -5.f, 5.f, inputs[POSITION4_INPUT].getVoltage(0)) : placeCasc3;
            float Inplace1 = rack::math::clamp(PlacePar[0] * (placeCasc1), -2.f, 2.f);
            float Inplace2 = rack::math::clamp(PlacePar[1] * (placeCasc2), -2.f, 2.f);
            float Inplace3 = rack::math::clamp(PlacePar[2] * (placeCasc3), -2.f, 2.f);
            float Inplace4 = rack::math::clamp(PlacePar[3] * (placeCasc4), -2.f, 2.f);
            PlaceInX = rack::simd::float_4{ Inplace1, Inplace2, -Inplace3 * 2, -Inplace4 * 2 };
            PlaceInY = rack::simd::float_4{ Inplace1 * 2, -Inplace2 * 2, Inplace3, -Inplace4 };
            rack::simd::float_4 ph_crossX = base_crossfade(rack::simd::sin(DT), FM1 * fmsg, rack::simd::abs(fmpar4));
            rack::simd::float_4 ph_crossY = base_crossfade(rack::simd::cos(DT), FM2 * fmsg, rack::simd::abs(fmpar4));
            PlaceX = PlaceInX + ph_crossX * Tradius;
            PlaceY = PlaceInY + ph_crossY * Tradius;
            Xs = PlaceX;
            Ys = PlaceY;
            //phase becomes placement in space and this is where 'FM happens cuz it is of course actually PM
            /*PlaceX.v = (PlaceInX.v + sse_mathfun_sin_ps(DT.v + FM1) * Tradius) ;
            PlaceY.v = (PlaceInY.v + sse_mathfun_cos_ps(DT.v + FM2) * Tradius) ;
            Xs.v = PlaceX.v;
            Ys.v = PlaceY.v; */

            for (int p = 0; p < maxsize; ++p) {
                rack::simd::float_4 P(p);
                rack::simd::float_4 Xsprev = Xs;
                rack::simd::float_4 Ysprev = Ys;
                Xs = Paths.xchange(a, Xsprev, Ysprev, wave);
                Ys = Paths.ychange(b, Xsprev, Ysprev, wave);

                rack::simd::float_4 nearcurr = rack::simd::floor(Current);
                rack::simd::float_4 iterab = Current - nearcurr;
                rack::simd::float_4 iterbe = 1.f - iterab;
                rack::simd::float_4 Xlerp = (iterab * Xs) + (iterbe * Xsprev);
                rack::simd::float_4 Ylerp = -((iterab * Ys) + (iterbe * Ysprev));
                Xouts = rack::simd::ifelse(P == nearcurr, Xlerp, Xouts);
                Youts = rack::simd::ifelse(P == nearcurr, Ylerp, Youts);

            }

            rack::simd::float_4 Xoutend = Xouts;
            rack::simd::float_4 Youtend = Youts;
            if (rangetype == 2) {
                dcRemoveX.process(Xouts);
                dcRemoveY.process(Youts);
                Xoutend = dcRemoveX.highpass();
                Youtend = dcRemoveY.highpass();
            }
            clickRemoveX.process(Xoutend);
            clickRemoveY.process(Youtend);
            Xoutend = clickRemoveX.lowpass();
            Youtend = clickRemoveY.lowpass();
            Xoutend = filty[0].process(Xoutend * 8.f, cutoff);
            Youtend = filty[1].process(Youtend * 8.f, cutoff);
            
            outputs[X_1_OUTPUT].setVoltage(Xoutend[0], 0);
            outputs[Y_1_OUTPUT].setVoltage(Youtend[0], 0);
            outputs[X_2_OUTPUT].setVoltage(Xoutend[1], 0);
            outputs[Y_2_OUTPUT].setVoltage(Youtend[1], 0);
            outputs[X_3_OUTPUT].setVoltage(Xoutend[2], 0);
            outputs[Y_3_OUTPUT].setVoltage(Youtend[2], 0);
            outputs[X_4_OUTPUT].setVoltage(Xoutend[3], 0);
            outputs[Y_4_OUTPUT].setVoltage(Youtend[3], 0);

            float mixX = 0.f;
            for (int m = 0; m < 4; ++m) {
                mixX += Xoutend[m];
            }
            mixX *= 0.35f;
            outputs[MIX_X_OUTPUT].setVoltage(mixX, 0);

            float mixY = 0.f;
            for (int m = 0; m < 4; ++m) {
                mixY += Youtend[m];
            }
            mixY *= 0.35f;
            outputs[MIX_Y_OUTPUT].setVoltage(mixY, 0);
    }

    json_t* dataToJson() override {
		json_t* rootJ = json_object();

		json_t* speedRangeJ = json_integer(rangetype);
        json_t* panelJ = json_integer(currPanel);

        json_object_set_new(rootJ, "Speed-Range", speedRangeJ);
        json_object_set_new(rootJ, "Panel", panelJ);

		return rootJ;
    }

	void dataFromJson(json_t* rootJ) override {
        json_t* speedRangeJ = json_object_get(rootJ, "Speed-Range");
        json_t* panelJ = json_object_get(rootJ, "Panel");
        if (speedRangeJ) rangetype = json_integer_value(speedRangeJ);
        if (panelJ) currPanel = json_integer_value(panelJ);

	}

};


struct SimWidgetBuffer : FramebufferWidget {
    SimoneModule* Simon;
    SimWidgetBuffer(SimoneModule* m) {
        Simon = m;
    }
    void step() override {
        FramebufferWidget::dirty = false;
        if (Simon->dirty) {
            FramebufferWidget::dirty = true;
            Simon->dirty = false;
        }
        FramebufferWidget::step();
    }
};

struct SimoneWidget : Widget {
    
    SimoneModule* Simon;

    rack::simd::float_4 TrailsX[MAX_LINE];
    rack::simd::float_4 TrailsY[MAX_LINE];
    int writespot = 0;
    SimoneWidget(SimoneModule* module, Vec topLeft) {
        Simon = module;
        box.pos = topLeft;

    }
    PathEquate Paths;
    int maxsize = 6;
    rack::simd::float_4 speed;
    float drawboxX;
    float drawboxY;
    rack::simd::float_4 currentframeX[20][20][8]{ 0 };
    rack::simd::float_4 currentframeY[20][20][8]{ 0 };
    rack::simd::float_4 lastframe1X[20][20][8]{ 0 };
    rack::simd::float_4 lastframe1Y[20][20][8]{ 0 };
    rack::simd::float_4 lastframe2X[20][20][8]{ 0 };
    rack::simd::float_4 lastframe2Y[20][20][8]{ 0 };
    rack::simd::float_4 lastframe3X[20][20][8]{ 0 };
    rack::simd::float_4 lastframe3Y[20][20][8]{ 0 };
    rack::simd::float_4 Wdt = 0.0;
    bool dtdown = false;

    void drawPolyLine(const DrawArgs& args, Vec* line, float opacity, float thick, float color[3], int size) {
        nvgBeginPath(args.vg);

        nvgStrokeWidth(args.vg, thick);
        nvgStrokeColor(args.vg, nvgRGBAf(color[0], color[1], color[2], opacity));
        nvgMoveTo(args.vg, line[0].x, line[0].y);
        for (int i = 1; i < size; ++i) {
            nvgLineTo(args.vg, line[i].x, line[i].y);
        }
        nvgStroke(args.vg);
        nvgClosePath(args.vg);
    }

    void step() override {

        drawboxX = box.size.x;
        drawboxY = box.size.y;

        speed = 0.04;
        switch ((int)Simon->rangetype) {
        case 0: {
            speed += (Simon->timePitch / 50.f);
            break;
        }
        case 1: {
            speed += log(Simon->timePitch / 50.f + 1);
            break;
        }
        case 2: {
            speed += log(Simon->timePitch / 150.f + 1) / 2.f;
            break;
        }
        }

        incrementPhase(speed, 4410, &Wdt, rack::simd::float_4(_2_PI));
        Widget::step();
    }

    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer == 1 && Simon) {
            nvgScissor(args.vg, 0, 0, drawboxX, drawboxY);
            nvgBeginPath(args.vg);
            nvgFillColor(args.vg, nvgRGBAf(0.62, 0.52, 0.75, 0.12));
            nvgRect(args.vg, 0, 0, drawboxX, drawboxY);
            nvgFill(args.vg);
            nvgClosePath(args.vg);


            float b = Simon->b;
            float a = Simon->a;
            float wave = Simon->wave;

            rack::simd::float_4 xds(0.f);
            rack::simd::float_4 yds(0.f);
            float driveless = (1.f - Simon->cutoff) * 0.2f;
            float drivemore = (1.f - Simon->cutoff) * 0.4f;

            simd::float_4 xdt = simd::sin(Wdt);
            simd::float_4 ydt = simd::cos(Wdt);
            for (int i = 0; i < 20; i += 6) {
                for (int j = 0; j < 20; j += 6) {
                    //use float_4 to create 4 locations at once
                    //idk what more optimization i can add to this before knowing shaders
                    simd::float_4 xind{ float(i), i + 1.f, i + 2.f, i + 3.f };
                    simd::float_4 yind{ float(j), j + 1.f, j + 2.f, j + 3.f };
                    xds = xdt + xind;
                    yds = ydt + yind;
                    for (int k = 0; k <= maxsize; k++) {

                        rack::simd::float_4 XDsprev = xds;
                        rack::simd::float_4 YDsprev = yds;

                        xds = Paths.xchange(a, XDsprev, YDsprev, wave);
                        yds = Paths.ychange(b, XDsprev, YDsprev, wave);

                        lastframe3X[i][j][k] = lastframe2X[i][j][k];
                        lastframe3Y[i][j][k] = lastframe2Y[i][j][k];
                        lastframe2X[i][j][k] = lastframe1X[i][j][k];
                        lastframe2Y[i][j][k] = lastframe1Y[i][j][k];
                        lastframe1X[i][j][k] = currentframeX[i][j][k];
                        lastframe1Y[i][j][k] = currentframeY[i][j][k];
                        currentframeX[i][j][k] = xds;
                        currentframeY[i][j][k] = yds;
                        if(k > 0) {
                            
                            for (int l = 0; l < 4; ++l) {
                                nvgBeginPath(args.vg);
                                nvgStrokeWidth(args.vg, 1.52);
                                nvgLineCap(args.vg, NVG_ROUND);
                                nvgStrokeColor(args.vg, nvgRGBAf(lerp(0.f, 1.f, -_PI, _PI, a + driveless),
                                    lerp(0.f, 1.f, -_PI, _PI, b + driveless),
                                    lerp(0.f, 1.f, -_2_PI, _2_PI, a + xds[l] + yds[l] + driveless),
                                    0.66 + (driveless / 2)));
                               
                                
                                nvgMoveTo(args.vg, lerp(0.f, drawboxX, -1.f, 1.f, currentframeX[i][j][k][l]),
                                    lerp(0.f, drawboxY, -1.f, 1.f, currentframeY[i][j][k][l]));
                                nvgLineTo(args.vg, lerp(0.f, drawboxX, -1.f, 1.f, lastframe1X[i][j][k][l]),
                                    lerp(0.f, drawboxY, -1.f, 1.f, lastframe1Y[i][j][k][l]));

                                nvgLineTo(args.vg, lerp(0.f, drawboxX, -1.f, 1.f, lastframe2X[i][j][k][l]),
                                    lerp(0.f, drawboxY, -1.f, 1.f, lastframe2Y[i][j][k][l]));

                                nvgLineTo(args.vg, lerp(0.f, drawboxX, -1.f, 1.f, lastframe3X[i][j][k][l]),
                                    lerp(0.f, drawboxY, -1.f, 1.f, lastframe3Y[i][j][k][l]));

                                nvgStroke(args.vg);
                            }
                        }
                          
                        
                    }
                }
            }

            Vec line1[MAX_LINE];
            Vec line2[MAX_LINE];
            Vec line3[MAX_LINE];
            Vec line4[MAX_LINE];
            if (writespot != Simon->follow->getWrite()) {
                Simon->follow->PeekPoints(TrailsX, TrailsY);
                writespot = Simon->follow->getWrite();
            }
            for (int i = 0; i < MAX_LINE; ++i) {
                rack::simd::float_4 one{ 1.f };
                rack::simd::float_4 lerpX = lerp(rack::simd::float_4(0.f), rack::simd::float_4(drawboxX), -one, one, TrailsX[i]);
                rack::simd::float_4 lerpY = lerp(rack::simd::float_4(0.f), rack::simd::float_4(drawboxY), -one, one, -TrailsY[i]);
                line1[i] = Vec(lerpX[0], lerpY[0]);
                line2[i] = Vec(lerpX[1], lerpY[1]);
                line3[i] = Vec(lerpX[2], lerpY[2]);
                line4[i] = Vec(lerpX[3], lerpY[3]);
            }
            float col1[3] = { 0.8f + driveless, 1.0f - drivemore, 0.04f };
            float col2[3] = { 0.8f + driveless, 0.04f - driveless, 1.f };
            float col3[3] = { 0.04f + drivemore, 0.8f - drivemore, 1.f };
            float col4[3] = { 0.04f + drivemore, 1.f - drivemore, 0.04f };
            drawPolyLine(args, line1, 0.6f, 0.96f, col1, MAX_LINE);
            nvgBeginPath(args.vg);
            nvgFillColor(args.vg, nvgRGBAf(col1[0], col1[1], col1[2], 0.56f));
            nvgRect(args.vg, lerp(0.f, drawboxX, -1.f, 1.f, TrailsX[MAX_LINE / 2][0]),
                lerp(0.f, drawboxY, -1.f, 1.f, -TrailsY[MAX_LINE / 2][0]), 2.f, 2.f);
            nvgFill(args.vg);
            drawPolyLine(args, line2, 0.6f, 0.96f, col2, MAX_LINE);
            nvgBeginPath(args.vg);
            nvgFillColor(args.vg, nvgRGBAf(col2[0], col2[1], col2[2], 0.56f));
            nvgRect(args.vg, lerp(0.f, drawboxX, -1.f, 1.f, TrailsX[MAX_LINE / 2][1]),
                lerp(0.f, drawboxY, -1.f, 1.f, -TrailsY[MAX_LINE / 2][1]), 2.f, 2.f);
            nvgFill(args.vg);
            drawPolyLine(args, line3, 0.6f, 0.96f, col3, MAX_LINE);
            nvgBeginPath(args.vg);
            nvgFillColor(args.vg, nvgRGBAf(col3[0], col3[1], col3[2], 0.56f));
            nvgRect(args.vg, lerp(0.f, drawboxX, -1.f, 1.f, TrailsX[MAX_LINE / 2][2]),
                lerp(0.f, drawboxY, -1.f, 1.f, -TrailsY[MAX_LINE / 2][2]), 2.f, 2.f);
            nvgFill(args.vg);
            drawPolyLine(args, line4, 0.6f, 0.96f, col4, MAX_LINE);
            nvgBeginPath(args.vg);
            nvgFillColor(args.vg, nvgRGBAf(col4[0], col4[1], col4[2], 0.56f));
            nvgRect(args.vg, lerp(0.f, drawboxX, -1.f, 1.f, TrailsX[MAX_LINE / 2][3]),
                lerp(0.f, drawboxY, -1.f, 1.f, -TrailsY[MAX_LINE / 2][3]), 2.f, 2.f);
            nvgFill(args.vg);

        }
        Widget::drawLayer(args, layer);
    }
};

using namespace LydD::Components;
struct SimonePanelWidget : ModuleWidget {

    //include struct for logo here so it has modules name
    #include "Theme/LogoLight.h"
    //name for panel file, same name for every type
    std::string panel;

    SimonePanelWidget(SimoneModule* module) {
        setModule(module);
        panel = PANEL;
        //set panel on init
        #include "Theme/initChoosePanel.h"

		addChild(createWidget<ScrewSilver>(Vec(15, 0)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 30, 0)));
		addChild(createWidget<ScrewSilver>(Vec(15, 365)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 30, 365)));

        addChild(createLightCentered<MediumLight<RedGreenBlueLight>>(Vec(273, 60), module, SimoneModule::RANGE_LIGHTS));

        addParam(createParam<HugePurpleKnob>(Vec(123, 158), module, SimoneModule::SPEED_PARAM));
        addParam(createParam<SmallPurpleKnob>(Vec(237, 145), module, SimoneModule::FM_PARAM));
        addParam(createParam<SmallPurpleKnob>(Vec(234, 190), module, SimoneModule::FILTER_PARAM));
        addParam(createParam<SmallPurpleKnob>(Vec(43, 235), module, SimoneModule::POSITION1_PARAM));
        addParam(createParam<SmallPurpleKnob>(Vec(43, 269), module, SimoneModule::POSITION2_PARAM));
        addParam(createParam<SmallPurpleKnob>(Vec(43, 303), module, SimoneModule::POSITION3_PARAM));
        addParam(createParam<SmallPurpleKnob>(Vec(43, 338), module, SimoneModule::POSITION4_PARAM));
        addParam(createParam<SmallPurpleKnob>(Vec(40, 119), module, SimoneModule::WAVE_PARAM));
        addParam(createParam<SmallPurpleKnob>(Vec(40, 160), module, SimoneModule::T_RAD_PARAM));
        addParam(createParam<Trimpot>(Vec(40, 192), module, SimoneModule::GAIN_ATTEN_PARAM));
        addParam(createParam<SmallPurpleKnob>(Vec(40, 37), module, SimoneModule::A_PARAM));
        addParam(createParam<SmallPurpleKnob>(Vec(40, 78), module, SimoneModule::B_PARAM));
        addParam(createParam<SmallPurpleKnob>(Vec(231, 235), module, SimoneModule::ITER1_PARAM));
        addParam(createParam<SmallPurpleKnob>(Vec(231, 269), module, SimoneModule::ITER2_PARAM));
        addParam(createParam<SmallPurpleKnob>(Vec(231, 303), module, SimoneModule::ITER3_PARAM));
        addParam(createParam<SmallPurpleKnob>(Vec(231, 338), module, SimoneModule::ITER4_PARAM));
        addParam(createParam<Trimpot>(Vec(105, 251), module, SimoneModule::OFFSET_PARAMS + 0));
        addParam(createParam<Trimpot>(Vec(178, 251), module, SimoneModule::OFFSET_PARAMS + 1));
        addParam(createParam<Trimpot>(Vec(205, 226), module, SimoneModule::OFFSET_PARAMS + 2));

        
        addParam(createParam<VCVButton>(Vec(270, 75), module, SimoneModule::RANGE_BUTTON_PARAM));

        addInput(createInput<PurplePort>(Vec(88.5, 199), module, SimoneModule::SPEED1_INPUT));
        addInput(createInput<PurplePort>(Vec(118.5, 225), module, SimoneModule::SPEED2_INPUT));
        addInput(createInput<PurplePort>(Vec(158.5, 225), module, SimoneModule::SPEED3_INPUT));
        addInput(createInput<PurplePort>(Vec(188.5, 199), module, SimoneModule::SPEED4_INPUT));
        addInput(createInput<SmallSilverPort>(Vec(269, 168), module, SimoneModule::FM_INPUT));
        addInput(createInput<SmallSilverPort>(Vec(269, 128), module, SimoneModule::FM_KNOB_INPUT));
        addInput(createInput<SmallSilverPort>(Vec(269, 205), module, SimoneModule::FILTER_INPUT));
        addInput(createInput<PurplePort>(Vec(10, 235), module, SimoneModule::POSITION1_INPUT));
        addInput(createInput<PurplePort>(Vec(10, 269), module, SimoneModule::POSITION2_INPUT));
        addInput(createInput<PurplePort>(Vec(10, 303), module, SimoneModule::POSITION3_INPUT));
        addInput(createInput<PurplePort>(Vec(10, 338), module, SimoneModule::POSITION4_INPUT));
        addInput(createInput<SmallSilverPort>(Vec(13, 139), module, SimoneModule::WAVE_INPUT));
        addInput(createInput<SmallSilverPort>(Vec(13, 180), module, SimoneModule::T_RAD_INPUT));
        addInput(createInput<SmallSilverPort>(Vec(13, 57), module, SimoneModule::A_INPUT));
        addInput(createInput<SmallSilverPort>(Vec(13, 98), module, SimoneModule::B_INPUT));
        addInput(createInput<PurplePort>(Vec(266, 235), module, SimoneModule::ITER1_INPUT));
        addInput(createInput<PurplePort>(Vec(266, 269), module, SimoneModule::ITER2_INPUT));
        addInput(createInput<PurplePort>(Vec(266, 303), module, SimoneModule::ITER3_INPUT));
        addInput(createInput<PurplePort>(Vec(266, 338), module, SimoneModule::ITER4_INPUT));


        addOutput(createOutput<PurplePort>(Vec(92, 295), module, SimoneModule::X_1_OUTPUT));
        addOutput(createOutput<PurplePort>(Vec(92, 324), module, SimoneModule::Y_1_OUTPUT));
        addOutput(createOutput<PurplePort>(Vec(122.5, 308), module, SimoneModule::X_2_OUTPUT));
        addOutput(createOutput<PurplePort>(Vec(122.5, 338), module, SimoneModule::Y_2_OUTPUT));
        addOutput(createOutput<PurplePort>(Vec(153.5, 308), module, SimoneModule::X_3_OUTPUT));
        addOutput(createOutput<PurplePort>(Vec(153.5, 338), module, SimoneModule::Y_3_OUTPUT));
        addOutput(createOutput<PurplePort>(Vec(185, 295), module, SimoneModule::X_4_OUTPUT));
        addOutput(createOutput<PurplePort>(Vec(185, 324), module, SimoneModule::Y_4_OUTPUT));
        addOutput(createOutput<PurplePort>(Vec(122.5, 278), module, SimoneModule::MIX_X_OUTPUT));
        addOutput(createOutput<PurplePort>(Vec(153.5, 278), module, SimoneModule::MIX_Y_OUTPUT));

        
        if (module) {
            SimWidgetBuffer* SimBuffer = new SimWidgetBuffer(module);
            SimoneWidget* simWidget = new SimoneWidget(module, Vec(69.5, 30.5));
            simWidget->setSize(Vec(160, 120));
            SimBuffer->addChild(simWidget);
            addChild(SimBuffer);

            //must be called 'logoPos'for all modules 
            Vec logoPos = Vec(((15.f * HP) / 3.9f) - 12.5, 363.f);
            SimoneModule* module = dynamic_cast<SimoneModule*>(this->module);
            assert(module);
            #include "Theme/LogoChild.h"
        }

    }

    //give struct to menu containing panel options
    #include "Theme/PanelList.h" 

    void appendContextMenu(Menu* menu) override {
        SimoneModule* module = dynamic_cast<SimoneModule*>(this->module);
        assert(module);

        #include "Theme/CreatePanelMenu.h"
    }

    void step() override {
        if (module) {
            //change panel 
        #include "Theme/UpdatePanel.h"
        }
        Widget::step();
    }

};

Model* modelSimone = createModel<SimoneModule, SimonePanelWidget>("Simone-Chaos");