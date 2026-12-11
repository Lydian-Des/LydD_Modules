#include "plugin.hpp"
#include "Lydapi/LydEnvelope.h"
#define MODULE_NAME FlatterModule
#define PANEL "Flatter_panel.svg"
#define HP 4


using namespace LydD;

static const int maxPolyphony = 1;
//i dont think i can do concurrent multichannel recursion **
// * 'return func()' cant reallly be branched like ifelse allows for
template<typename T = float, int C = 2, typename P = T> 
struct NChannel_Wave_Folder {
    int loops = 0;
    int maxloop = 10;
    P gain;
    P bias;
    P low_limit;
    P hi_limit;
    void reset() {
        loops = 0;
        low_limit = P(-5);
        hi_limit = P(5);
        bias = P(0);
        gain = P(1);
    }
    NChannel_Wave_Folder() {
        this->reset();
    }
    void Set_Gain(P g) {
        gain = g;
    }
    void Set_Bias(P b) {
        bias = b;
    }
    void Set_Limits(P low, P hi) {
        low_limit = low;
        hi_limit = hi;
    }
    //the branching conditions of recursion cant be run multichannel [array style]
    T Recurse_Fold(T Val) {
        bool ishi = (Val) > (hi_limit + bias);
        bool islow = (Val) < (low_limit + bias);
        T newval = (ishi) ? hi_limit - (Val - hi_limit) : (islow) ? low_limit - (Val - low_limit) : Val;
        if (newval == Val || loops >= maxloop) {
            loops = 0;
            return newval; //is inside limits after fold
        }

        if ((newval > hi_limit || newval < low_limit) && loops < maxloop) {
            loops += 1;
            return Recurse_Fold(newval);
        }

        return newval;
    }

    FrameStereo<T, C> process(FrameStereo<T, C> in) {
        FrameStereo<T, C> out;
        for (int c = 0; c < C; ++c) {
            out[c] = Recurse_Fold(in[c] * gain);
        }
        return out;
    }

};

struct FlatterModule : Module
{
    enum ParamIds {
        CUTOFF_1_PARAM, 
        RESON_PARAM,
        F_GAIN_PARAM,
        FEED_PARAM,
        CUTOFF_2_PARAM,
        COMIX_PARAM,
        PURGE_BUTTON,
        NUM_PARAMS
	};
    enum InputIds {
        CUTOFF_1_INPUT,
        RESON_INPUT,
        F_GAIN_INPUT,
        FEED_INPUT,
        CUTOFF_2_INPUT,
        COMIX_INPUT,
        ENUMS(AUDIO_IN, 2),
        NUM_INPUTS
	};
    enum OutputIds {
        ENUMS(AUDIO_OUT, 2),
        NUM_OUTPUTS
	};
    enum LightIds {
        ENUMS(CUT_LIGHT, 6),
        ENUMS(BAND_LIGHT, 3),
        ENUMS(CROSS_LIGHT, 3),
        ENUMS(FOLD_LIGHT, 3),
        ENUMS(MIX_LIGHT, 3),
        NUM_LIGHTS
    };

    #include "Theme/PanelVars.h"

    int loopCounter = 0;
    
    FrameStereo<float, 2> Lane1;
    FrameStereo<float, 2> Lane2;
    FrameStereo<float, 2> AP1;
    FrameStereo<float, 2> AP2;

    float Cutoff;
    float MCut;
    float Resonance;
    float FGain;
    float FeedCross;
    float CoMix;
    float ResLi;

    bool Purge;
    bool _purg;
    bool isinCut;
    bool isinRes;
    bool isinFGain;
    bool isinFeed;
    bool isinMCut;
    bool isinComix;
    bool isinAud[2];
    //0 for up filter, 1 for down filter
    //just make 2 lanes of allpass, maybe even like 12 total
    LydD::Filter::Simple_LP<FrameStereo<float, 2>, float> Lowke[2];
    LydD::Filter::AllPass2nd<FrameStereo<float, 2>, float> AP2s[2];
    LydD::Filter::AllPass2nd<FrameStereo<float, 2>, float> _LaneL[5];
    LydD::Filter::AllPass2nd<FrameStereo<float, 2>, float> _LaneR[5];
    NChannel_Wave_Folder<float, 2> _fold;

    FlatterModule() {
        config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, NUM_LIGHTS);
        configParam(CUTOFF_1_PARAM, -2.f, 2.f, 0.f, "AP 1 Cutoff");
        configParam(RESON_PARAM, 0.f, 1.f, 0.f, "Resonance");
        configParam(F_GAIN_PARAM, 0.25f, 4.f, 1.f, "Drive");
        configParam(FEED_PARAM, -1.f, 1.f, 0.f, "Feedback / Cross");
        configParam(CUTOFF_2_PARAM, -2.f, 2.f, 0.f, "AP 2 Cutoff");
        configParam(COMIX_PARAM, 0.f, 1.f, 0.f, "Co-Mix");
        configParam(PURGE_BUTTON, 0.f, 1.f, 0.f, "Purge");

        
        configInput(CUTOFF_1_INPUT, "AP1 Cutoff");
        configInput(RESON_INPUT, "BandWidth / Resonance");
        configInput(F_GAIN_INPUT, "Gain / Fold");
        configInput(FEED_INPUT, "Feedback / Crossfeed");
        configInput(CUTOFF_2_INPUT, "AP2 Cutoff");
        configInput(COMIX_INPUT, "Lane Mix");

        configInput(AUDIO_IN + 0, "Left Audio");
        configInput(AUDIO_IN + 1, "Right Audio");

        configOutput(AUDIO_OUT + 0, "Left Audio");
        configOutput(AUDIO_OUT + 1, "Right Audio");
       // #include "Theme/setDefaultInit.h"
    }

    

    void process(const ProcessArgs& args) override {
  
        if (loopCounter % 8 == 0) {
            checkInputs(args);  
            setLights();
            setParams(args);

        }
        foldandpass(args);

        loopCounter++;
        if (loopCounter % 2048 == 0) {
            loopCounter = 0;
        }
    }


    void checkInputs(const ProcessArgs& args) {
            isinCut = inputs[CUTOFF_1_INPUT].isConnected();
            isinRes = inputs[RESON_INPUT].isConnected();
            isinFGain = inputs[F_GAIN_INPUT].isConnected();
            isinFeed = inputs[FEED_INPUT].isConnected();
            isinMCut = inputs[CUTOFF_2_INPUT].isConnected();
            isinComix = inputs[COMIX_INPUT].isConnected();
            for (int i = 0; i < 2; ++i) {
                isinAud[i] = inputs[AUDIO_IN + i].isConnected();
            }
    }
    void setParams(const ProcessArgs& args) {
        float mtpar = params[COMIX_PARAM].value;
        float mtin = isinComix ? inputs[COMIX_INPUT].getVoltage(0) * 0.2f: 0.f;
        CoMix = rack::math::clamp(mtpar + mtin, 0.f, 1.f) * 0.5f;

        float respar = params[RESON_PARAM].value;
        float resin = isinRes ? inputs[RESON_INPUT].getVoltage(0) * 0.2f: 0.f;
        ResLi = rack::math::clamp(respar + resin, 0.f, 1.f);
        Resonance = (1.f - ResLi) * 5000.f + 150.f;// bandwidth from 150hz to 5150hz @ inverse to knob


        float fbpar = params[FEED_PARAM].value;
        float fbin = isinFeed ? inputs[FEED_INPUT].getVoltage(0) * 0.2f : 0.f;
        FeedCross = rack::math::clamp(fbpar + fbin, -1.f, 1.f);
        FeedCross *= 0.95f;

        float cutpar = params[CUTOFF_1_PARAM].value;
        float cutin = isinCut ? inputs[CUTOFF_1_INPUT].getVoltage(0) : 0.f;
        cutin = rack::math::clamp(cutin, -6.f, 6.f);
        float ccom = cutpar + cutin;       
        Cutoff = VoltToFreq(ccom, 0.f, 523.25f);

        float mcpar = params[CUTOFF_2_PARAM].value;
        float mcin = isinMCut ? inputs[CUTOFF_2_INPUT].getVoltage(0) : cutin;//normal inputs
        float mcom = mcpar + mcin;      
        MCut = VoltToFreq(mcom, 0.f, 523.25f);

        AP2s[0].setCoeffs(Cutoff, Resonance, args.sampleRate);
        AP2s[1].setCoeffs(MCut, Resonance, args.sampleRate);
        for (int l = 0; l < 5; ++l) {
            _LaneL[l].copyCoeffs(&AP2s[0]);
            _LaneR[l].copyCoeffs(&AP2s[1]);
        }
        Lowke[0].Set_Cutoff(8000.f, args.sampleRate);
        Lowke[1].Set_Cutoff(8000.f, args.sampleRate);

        float fgpar = params[F_GAIN_PARAM].value;
        float fgin = isinFGain ? inputs[F_GAIN_INPUT].getVoltage(0) * 0.5f : 0.f;
        FGain = rack::math::clamp(fgpar + fgin, 0.25f, 5.f);


        _fold.Set_Gain(FGain);
        _fold.Set_Limits(-9.f, 9.f);


        momentButton(params[PURGE_BUTTON].value, &Purge, &_purg);
        if (Purge) {
            for (int i = 0; i < 2; ++i) {
                AP2s[i].reset();
                Lowke[i].clear();
            }
            for (int i = 0; i < 5; ++i) {
                _LaneL[i].reset();
                _LaneR[i].reset();
            }
            _fold.reset();
            Lane1 = 0.f;
            Lane2 = 0.f;
            AP1 = 0.f;
            AP2 = 0.f;
        }
    }

    void foldandpass(const ProcessArgs& args) {
        float newinL = isinAud[0] ? inputs[AUDIO_IN + 0].getVoltage(0) : 0.f;
        float newinR = isinAud[1] ? inputs[AUDIO_IN + 1].getVoltage(0) : newinL;
        FrameStereo<float, 2> newinsL1(newinL, newinR);
        //FrameStereo<float, 2> newinsL2(newinR, newinR);


        bool crs = FeedCross < 0.f;
        Lane1 = newinsL1 + (crs ? AP2 * FeedCross : AP1 * -FeedCross);
        Lane1 = smooth_clamp(Lane1, -9.f, 9.f, 2.f);
        Lane2 = newinsL1 + (crs ? AP1 * FeedCross : AP2 * -FeedCross);
        Lane2 = smooth_clamp(Lane2, -9.f, 9.f, 2.f);


        AP1 = AP2s[0].process(Lane1);
        AP2 = AP2s[1].process(Lane2);
        //cascaded serial process of allpasses
        for (int l = 0; l < 5; ++l) {
            AP1 = _LaneL[l].process(AP1);
            AP2 = _LaneR[l].process(AP2);
        }
        //cut excessive highs
        AP1 = Lowke[0].process(AP1);
        AP2 = Lowke[1].process(AP2);


        float apmixl = (AP1[0] * (1.f - CoMix)) + (AP2[0] * CoMix);
        float apmixr = (AP2[1] * (1.f - CoMix)) + (AP1[1] * CoMix);
        FrameStereo<float, 2> blend(apmixl, apmixr);

        FrameStereo<float, 2> FIG = smooth_clamp(blend, -9.f, 9.f, 2.f);
        FrameStereo<float, 2> OUT = _fold.process(FIG);

        outputs[AUDIO_OUT + 0].setVoltage(OUT[0], 0);
        outputs[AUDIO_OUT + 1].setVoltage(OUT[1], 0);
    }


    void setLights() {
        float  c_r, c_b, c_g;
        LydD::Components::HSLtoRGB(Cutoff / 8.f, 0.75f, 0.5f, &c_r, &c_b, &c_g);
        lights[CUT_LIGHT + 0].setBrightness(c_r / 255.f);
        lights[CUT_LIGHT + 1].setBrightness(c_b / 255.f);
        lights[CUT_LIGHT + 2].setBrightness(c_g / 255.f);
        float  m_r, m_b, m_g;
        LydD::Components::HSLtoRGB(MCut / 8.f, 0.75f, 0.5f, &m_r, &m_b, &m_g);
        lights[CUT_LIGHT + 3].setBrightness(m_r / 255.f);
        lights[CUT_LIGHT + 4].setBrightness(m_b / 255.f);
        lights[CUT_LIGHT + 5].setBrightness(m_g / 255.f);

        float  b_r, b_b, b_g;
        LydD::Components::HSLtoRGB(285.f - (ResLi * 155.f), 0.75f, 0.5f, &b_r, &b_b, &b_g);
        lights[BAND_LIGHT + 0].setBrightness(b_r / 255.f);
        lights[BAND_LIGHT + 1].setBrightness(ResLi * b_b / 255.f);
        lights[BAND_LIGHT + 2].setBrightness(b_g / 255.f);

        lights[FOLD_LIGHT + 0].setBrightness(FGain / 3.5f);
        lights[FOLD_LIGHT + 1].setBrightness(0.f);
        lights[FOLD_LIGHT + 2].setBrightness(FGain / 9.f);

        if (FeedCross >= 0.f) {
            lights[CROSS_LIGHT + 0].setBrightness(FeedCross);
            lights[CROSS_LIGHT + 1].setBrightness(FeedCross);
            lights[CROSS_LIGHT + 2].setBrightness(0.1f);
        }
        else {
            lights[CROSS_LIGHT + 0].setBrightness(0.1f);
            lights[CROSS_LIGHT + 1].setBrightness(-FeedCross);
            lights[CROSS_LIGHT + 2].setBrightness(-FeedCross);
        }

        lights[MIX_LIGHT + 0].setBrightness(CoMix * 2.f);
        lights[MIX_LIGHT + 1].setBrightness(CoMix * 0.2f);
        lights[MIX_LIGHT + 2].setBrightness(CoMix * 1.45f);

    }
    void onReset(const ResetEvent& e) override {
        for (int i = 0; i < 2; ++i) {
            AP2s[i].reset(); 
            Lowke[i].clear();
        }
        for (int i = 0; i < 5; ++i) {
            _LaneL[i].reset();
            _LaneR[i].reset();
        }

        _fold.reset();
        Lane1 = 0.f;
        Lane2 = 0.f;
        AP1 = 0.f;
        AP2 = 0.f;
        Module::onReset(e);
    }
    //no panels yet but will be so the variables still exist
    json_t* dataToJson() override {
        json_t* rootJ = json_object();
        json_t* panelJ = json_integer(currPanel);
        json_object_set_new(rootJ, "Panel", panelJ);

        return rootJ;
    }

    void dataFromJson(json_t* rootJ) override {
        json_t* panelJ = json_object_get(rootJ, "Panel");
        if (panelJ) currPanel = json_integer_value(panelJ);
        
    }

};


using namespace LydD::Components;
struct FlatterStar1 : TColorSVGLight {
    FlatterStar1() {
        this->setSvg(Svg::load(asset::plugin(pluginInstance, "res/Flatterstars/Star1.svg")));
    }
};
struct FlatterStar2 : TColorSVGLight {
    FlatterStar2() {
        this->setSvg(Svg::load(asset::plugin(pluginInstance, "res/Flatterstars/Star2.svg")));
    }
};
struct FlatterStar3 : TColorSVGLight {
    FlatterStar3() {
        this->setSvg(Svg::load(asset::plugin(pluginInstance, "res/Flatterstars/Star3.svg")));
    }
};
struct FlatterStar4 : TColorSVGLight {
    FlatterStar4() {
        this->setSvg(Svg::load(asset::plugin(pluginInstance, "res/Flatterstars/Star4.svg")));
    }
};


struct FlatterPanelWidget : ModuleWidget {

    //include struct for logo here so it has modules name
    #include "Theme/LogoLight.h"
    std::string panel;

    FlatterPanelWidget(FlatterModule* module) {
        setModule(module);
        panel = PANEL;
        //set panel on init
        //#include "Theme/initChoosePanel.h"
        setPanel(APP->window->loadSvg(asset::plugin(pluginInstance, "res/Flatter_panel.svg")));

		addChild(createWidget<ScrewSilver>(Vec(1, 0)));
		//addChild(createWidget<ScrewSilver>(Vec(box.size.x - 30, 0)));
		//addChild(createWidget<ScrewSilver>(Vec(15, 365)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 16, 365)));

        addChild(createLightParam<VCVLightSlider<RedGreenBlueLight>>(Vec(4.96, 51.26), module, FlatterModule::CUTOFF_1_PARAM, FlatterModule::CUT_LIGHT + 0));
        addChild(createLightParam<VCVLightSlider<RedGreenBlueLight>>(Vec(35.01, 51.26), module, FlatterModule::CUTOFF_2_PARAM, FlatterModule::CUT_LIGHT + 3));

        addParam(createParam<SmallPurpleKnob>(Vec(18.66, 127.63), module, FlatterModule::RESON_PARAM));
        addParam(createParam<SmallPurpleKnob>(Vec(4., 169.86), module, FlatterModule::F_GAIN_PARAM));
        addParam(createParam<SmallPurpleKnob>(Vec(33.32, 155.16), module, FlatterModule::FEED_PARAM));
        addParam(createParam<SmallPurpleKnob>(Vec(18.66, 197.41), module, FlatterModule::COMIX_PARAM));
        addParam(createParam<TinyButton>(Vec(23, 37), module, FlatterModule::PURGE_BUTTON));

        addInput(createInput<SmallSilverPort>(Vec(6.81, 228.4), module, FlatterModule::CUTOFF_1_INPUT));
        addInput(createInput<SmallSilverPort>(Vec(6.81, 257.02), module, FlatterModule::RESON_INPUT));
        addInput(createInput<SmallSilverPort>(Vec(6.81, 285.9), module, FlatterModule::F_GAIN_INPUT));

        addInput(createInput<SmallSilverPort>(Vec(37.19, 228.4), module, FlatterModule::CUTOFF_2_INPUT));
        addInput(createInput<SmallSilverPort>(Vec(37.19, 257.02), module, FlatterModule::FEED_INPUT));
        addInput(createInput<SmallSilverPort>(Vec(37.19, 285.9), module, FlatterModule::COMIX_INPUT));



        addInput(createInput<PurplePort>(Vec(3.31, 310), module, FlatterModule::AUDIO_IN + 0));
        addInput(createInput<PurplePort>(Vec(3.31, 340), module, FlatterModule::AUDIO_IN + 1));

        addOutput(createOutput<PurplePort>(Vec(33.8, 310), module, FlatterModule::AUDIO_OUT + 0));
        addOutput(createOutput<PurplePort>(Vec(33.8, 340), module, FlatterModule::AUDIO_OUT + 1));


        addChild(createLightCentered<FlatterStar1>(Vec(51.57, 146.17), module, FlatterModule::BAND_LIGHT));
        addChild(createLightCentered<FlatterStar2>(Vec(12.87, 163.15), module, FlatterModule::FOLD_LIGHT));
        addChild(createLightCentered<FlatterStar3>(Vec(49.64, 193.79), module, FlatterModule::CROSS_LIGHT));
        addChild(createLightCentered<FlatterStar4>(Vec(8.66, 211.37), module, FlatterModule::MIX_LIGHT));


        if (module) {

            //must be called 'logoPos'for all modules 
            Vec logoPos = Vec(((15.f * HP) / 2.f) - 12.5, 363.f);
            FlatterModule* module = dynamic_cast<FlatterModule*>(this->module);
            assert(module);
            #include "Theme/LogoChild.h"
        }

        
    }

    //give struct to menu containing panel options
    //#include "Theme/PanelList.h" 

   /* void appendContextMenu(Menu* menu) override {
        FlatterModule* module = dynamic_cast<FlatterModule*>(this->module);
        assert(module);
        //#include "Theme/CreatePanelMenu.h"
    }*/

    /*void step() override {
        if (module) {
            //change panel 
            //#include "Theme/UpdatePanel.h"
        }
        Widget::step();
    }*/

};

Model* modelFlatter = createModel<FlatterModule, FlatterPanelWidget>("Flatter_Allpass");