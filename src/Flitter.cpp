#include "plugin.hpp"
#include "Lydapi/LydEnvelope.h"
#define MODULE_NAME FlitterModule
#define PANEL "Flitter_panel.svg"
#define HP 4


using namespace LydD;

static const int maxPolyphony = 1;




struct FlitterModule : Module
{
    enum ParamIds {
        CUTOFF_PARAM,
        RES_PARAM,
        FTYPE_PARAM,
        INFLUENCE_PARAM,
        ASPD_SWITCH,
        RSPD_SWITCH,
        NUM_PARAMS
	};
    enum InputIds {
        CUTOFF_INPUT,
        RES_INPUT,
        FTYPE_INPUT,
        INFLUENCE_INPUT,
        ENUMS(AUDIO_IN, 2),
        NUM_INPUTS
	};
    enum OutputIds {
        ENV_OUT,
        ENUMS(AUDIO_OUT, 2),
        NUM_OUTPUTS
	};
    enum LightIds {
        ENUMS(CUT_LIGHT, 3),
        ENUMS(BUMP_LIGHT, 3),
        ENUMS(TYPE_LIGHT, 3),
        ENUMS(INFL_LIGHT, 3),
        NUM_LIGHTS
    };

    #include "Theme/PanelVars.h"

    int loopCounter = 0;
    
    bool isinCut = false;
    bool isinRes = false;
    bool isinFtype = false;
    bool isinInflu = false;
    bool isinExt = false;
    bool isinL = false;
    bool isinR = false;
    float aspeed = 0;
    float rspeed = 0;

    int infldir = 1;
    int Env_Range = 0;
    float CutPar = 0.f;
    FrameStereo<float, 2> Cutoff;
    FrameStereo<float, 2> Resonance;
    float FType = 0.f;
    float Influence = 0.f;
    FrameStereo<float, 2> Envel_Pre;
    FrameStereo<float, 2> Envel;
    float Left = 0.f;
    float Right = 0.f;
    FrameStereo<float, 2> Stereo;
    LydD::Envelope::Envelope_Follower<FrameStereo<float, 2>, float> _flatter;
    LydD::Filter::Multi_Channel_BiQuad_Filter<float, 2, LydD::Filter::BiQuad_Types::LOWPASS, FrameStereo<float, 2>> _Low;
    LydD::Filter::Multi_Channel_BiQuad_Filter<float, 2, LydD::Filter::BiQuad_Types::BANDPASS, FrameStereo<float, 2>> _Band;
    LydD::Filter::Multi_Channel_BiQuad_Filter<float, 2, LydD::Filter::BiQuad_Types::HIGHPASS, FrameStereo<float, 2>> _Hi;
    LydD::Filter::Multi_Channel_BiQuad_Filter<float, 2, LydD::Filter::BiQuad_Types::NOTCH, FrameStereo<float, 2>> _Notch;
    LydD::Delay::FixedDelayLine<float, 220> _stereoize;
    rack::dsp::BooleanTrigger _sync;

    FlitterModule() {
        config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, NUM_LIGHTS);
        configParam(CUTOFF_PARAM, -4.f, 4.f, 0.f, "Cutoff");
        configParam(RES_PARAM, 0.f, 2.f, 0.f, "Resonance");
        configParam(FTYPE_PARAM, 0.f, 4.f, 0.f, "Filter Type");
        configParam(INFLUENCE_PARAM, -1.f, 1.f, 0.f, "Influence");
        configSwitch(ASPD_SWITCH, 0.f, 2.f, 0.f, "Attack Speed");
        configSwitch(RSPD_SWITCH, 0.f, 2.f, 0.f, "Release Speed");

        configInput(CUTOFF_INPUT, "Cutoff");
        configInput(RES_INPUT, "Resonance");
        configInput(FTYPE_INPUT, "Filter Type - Morph");
        configInput(INFLUENCE_INPUT, "Influence");

        configInput(AUDIO_IN + 0, "Left Audio");
        configInput(AUDIO_IN + 1, "Right Audio");

        configOutput(ENV_OUT, "Envelope Follow");
        configOutput(AUDIO_OUT + 0, "Left Audio");
        configOutput(AUDIO_OUT + 1, "Right Audio");
       // #include "Theme/setDefaultInit.h"
    }

    

    void process(const ProcessArgs& args) override {
  
        if (loopCounter % 4 == 0) {
            checkInputs(args);  
            setParams(args);
            setLights();
        }

        generateOutput(args);

        loopCounter++;
        if (loopCounter % 2520 == 0) {
            loopCounter = 0;
        }
    }


    void checkInputs(const ProcessArgs& args) {
        isinCut = inputs[CUTOFF_INPUT].isConnected();
        isinRes = inputs[RES_INPUT].isConnected();
        isinFtype = inputs[FTYPE_INPUT].isConnected();
        isinInflu = inputs[INFLUENCE_INPUT].isConnected();
        isinL = inputs[AUDIO_IN + 0].isConnected();
        isinR = inputs[AUDIO_IN + 1].isConnected();
    }
    void setParams(const ProcessArgs& args) {

        switch (int(params[ASPD_SWITCH].value)) {
            case 0: {
                aspeed = 15.f;
                break;
            }
            case 1: {
                aspeed = 45.f;
                break;
            }
            case 2: {
                aspeed = 70.f;
                break;
            }
        }
        switch (int(params[RSPD_SWITCH].value)) {
        case 0: {
            rspeed = 28.f;
            break;
        }
        case 1: {
            rspeed = 56.f;
            break;
        }
        case 2: {
            rspeed = 84.f;
            break;
        }
        }

        float respar = params[RES_PARAM].value;
        float resin = isinRes ? inputs[RES_INPUT].getVoltage(0) / 5.f : 0.f;
        Resonance[0] = LydD::clamp((respar + resin) * 4.7f, _inv_sqrt_2, 4.7f);
        Resonance[1] = Resonance[0];
        _flatter.Set_Lag(aspeed, rspeed, args.sampleTime);

        float curpar =  params[FTYPE_PARAM].value;
        float curin = isinFtype ? inputs[FTYPE_INPUT].getVoltage(0) / 2.f : 0.f;
        FType = rack::math::clamp(curpar + curin, 0.f, 3.999f);
        float infpar = params[INFLUENCE_PARAM].value;
        float infin = isinInflu ? inputs[INFLUENCE_INPUT].getVoltage(0) / 5.f : 0.f;
        Influence = rack::math::clamp(infpar + infin, -1.f, 1.f);
        infldir = LydD::sgn(Influence);

    }
    void generateOutput(const ProcessArgs& args) {


        float posinf = Influence * 4.4f;
        float l = isinL ? inputs[AUDIO_IN + 0].getVoltage(0) : 0.f;
        float r = isinR ? inputs[AUDIO_IN + 1].getVoltage(0) : _stereoize.process(l);
        Stereo = FrameStereo<float, 2>(l, r);
        
        Envel_Pre = _flatter.process(Stereo);
        Envel = Envel_Pre * posinf;

        float cutpar = params[CUTOFF_PARAM].value;
        float cutin = isinCut ? inputs[CUTOFF_INPUT].getVoltage(0) : 0.f;
        CutPar = VoltToFreq(cutpar + cutin, 0.f, 523.25f);
        Cutoff = VoltToFreq(cutpar + cutin + Envel, FrameStereo<float, 2>(0.f), FrameStereo<float, 2>(523.25f)) / args.sampleRate;
        Cutoff = LydD::clamp(Cutoff, 0.f, 0.4f);

        _Low.setParameters(Cutoff, Resonance, 0.f);
        _Band.setParameters(Cutoff, Resonance, 0.f);
        _Hi.setParameters(Cutoff, Resonance, 0.f);
        _Notch.setParameters(Cutoff, Resonance, 0.f);

        int cross = int(FType);
        float crfrac = FType - cross;
        FrameStereo<float, 2> signal;

        //process all filters in parallel and morph between them
        switch (cross) {
        case 0: {
            signal = base_crossfade(_Low.process(Stereo), _Band.process(Stereo), crfrac);
            break;
        }
        case 1: {
            signal = base_crossfade(_Band.process(Stereo), _Hi.process(Stereo), crfrac);
            break;
        }
        case 2: {
            signal = base_crossfade(_Hi.process(Stereo), _Notch.process(Stereo), crfrac);
            break;
        }
        case 3: {
            signal = base_crossfade(_Notch.process(Stereo), _Low.process(Stereo), crfrac);
            break;
        }
        }
        FrameStereo<float, 2> gain(1.f);
        switch (Env_Range) {
        case 0: {
            gain = Envel_Pre; //positive
            break;
        }
        case 1: {
            gain = -Envel_Pre; //negative
            break;
        }
        case 2: {
            gain = Envel_Pre * Influence; //based on influence
            break;
        }
        }

        outputs[ENV_OUT].setVoltage(gain[0] * 5.f, 0);

        outputs[AUDIO_OUT + 0].setVoltage(signal[0], 0);
        outputs[AUDIO_OUT + 1].setVoltage(signal[1], 0);
    }

    void setLights() {
        float  c_r, c_b, c_g;
        LydD::Components::HSLtoRGB(CutPar / 8.f, 0.75f, 0.5f, &c_r, &c_b, &c_g);
        lights[CUT_LIGHT + 0].setBrightness(c_r / 255.f);
        lights[CUT_LIGHT + 1].setBrightness(c_b / 255.f);
        lights[CUT_LIGHT + 2].setBrightness(c_g / 255.f);

        FrameStereo<float, 2> bum = Envel_Pre / 2.f;
        lights[BUMP_LIGHT + 0].setBrightness(bum[1]);
        lights[BUMP_LIGHT + 1].setBrightness(Resonance[0] / 2.7f);
        lights[BUMP_LIGHT + 2].setBrightness(bum[0]);


        int tcross = int(FType);
        float tcfrac = FType - tcross;
        float h = 20.f;
        switch (tcross) {
        case 0: {
            h = base_crossfade(20.f, 110.f, tcfrac) ;

            break;
        }
        case 1: {
            h = base_crossfade(110.f, 200.f, tcfrac);

            break;
        }
        case 2: {
            h = base_crossfade(200.f, 290.f, tcfrac);

            break;
        }
        case 3: {
            h = base_crossfade(290.f, 380.f, tcfrac);

            break;
        }
        }
        float  t_r, t_b, t_g;
        LydD::Components::HSLtoRGB(h, 0.75f, 0.5f, &t_r, &t_b, &t_g);
        lights[TYPE_LIGHT + 0].setBrightness(t_r / 255.f);
        lights[TYPE_LIGHT + 1].setBrightness(t_b / 255.f);
        lights[TYPE_LIGHT + 2].setBrightness(t_g / 255.f);

        if (Influence >= 0.f) {
            lights[INFL_LIGHT + 0].setBrightness(Influence * 0.1f);
            lights[INFL_LIGHT + 1].setBrightness(Influence * 0.9f);
            lights[INFL_LIGHT + 2].setBrightness(0.01f);
        }
        else {
            lights[INFL_LIGHT + 0].setBrightness(0.01f);
            lights[INFL_LIGHT + 1].setBrightness(-Influence * 0.9f);
            lights[INFL_LIGHT + 2].setBrightness(-Influence * 0.1f);
        }
    }
    void onReset(const ResetEvent& e) override {
        _flatter.reset();
        _Low.reset();
        _Hi.reset();
        _Band.reset();
        _Notch.reset();
        Module::onReset(e);
    }
    //no panels yet but will be so the variables still exist
    json_t* dataToJson() override {
        json_t* rootJ = json_object();
        json_t* panelJ = json_integer(currPanel);
        json_t* envJ = json_integer(Env_Range);
        json_object_set_new(rootJ, "Panel", panelJ);
        json_object_set_new(rootJ, "Env", envJ);

        return rootJ;
    }

    void dataFromJson(json_t* rootJ) override {
        json_t* panelJ = json_object_get(rootJ, "Panel");
        json_t* envJ = json_object_get(rootJ, "Env");
        if (panelJ) currPanel = json_integer_value(panelJ);
        if (envJ) Env_Range = json_integer_value(envJ);
        
    }

};


using namespace LydD::Components;
struct FlitterFrond1 : TColorSVGLight {
    FlitterFrond1() {
        this->setSvg(Svg::load(asset::plugin(pluginInstance, "res/Flitterfronds/Frond1.svg")));
    }
};
struct FlitterFrond2 : TColorSVGLight {
    FlitterFrond2() {
        this->setSvg(Svg::load(asset::plugin(pluginInstance, "res/Flitterfronds/Frond2.svg")));
    }
};
struct FlitterFrond3 : TColorSVGLight {
    FlitterFrond3() {
        this->setSvg(Svg::load(asset::plugin(pluginInstance, "res/Flitterfronds/Frond3.svg")));
    }
};

struct FlitterPanelWidget : ModuleWidget {

    //include struct for logo here so it has modules name
    #include "Theme/LogoLight.h"
    std::string panel;

    FlitterPanelWidget(FlitterModule* module) {
        setModule(module);
        panel = PANEL;
        //set panel on init
        //#include "Theme/initChoosePanel.h"
        setPanel(APP->window->loadSvg(asset::plugin(pluginInstance, "res/Flitter_panel.svg")));

		addChild(createWidget<ScrewSilver>(Vec(1, 0)));
		//addChild(createWidget<ScrewSilver>(Vec(box.size.x - 30, 0)));
		//addChild(createWidget<ScrewSilver>(Vec(15, 365)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 16, 365)));

        addChild(createLightParam<VCVLightSlider<RedGreenBlueLight>>(Vec(3.7, 43.5), module, FlitterModule::CUTOFF_PARAM, FlitterModule::CUT_LIGHT));
        addParam(createParam<PurpleKnob>(Vec(5.25, 131.72), module, FlitterModule::RES_PARAM));
        addParam(createParam<SmallPurpleKnob>(Vec(31.95, 163.85), module, FlitterModule::FTYPE_PARAM));
        addParam(createParam<SmallPurpleKnob>(Vec(6.36, 192.62), module, FlitterModule::INFLUENCE_PARAM));
        addParam(createParam<RectangularSwitch>(Vec(38.81, 62.49), module, FlitterModule::ASPD_SWITCH));
        addParam(createParam<RectangularSwitch>(Vec(38.81, 95.49), module, FlitterModule::RSPD_SWITCH));

        addInput(createInput<PurplePort>(Vec(3.31, 313), module, FlitterModule::AUDIO_IN + 0));
        addInput(createInput<PurplePort>(Vec(3.31, 340), module, FlitterModule::AUDIO_IN + 1));
        addInput(createInput<SmallSilverPort>(Vec(21.55, 231.76), module, FlitterModule::CUTOFF_INPUT));
        addInput(createInput<SmallSilverPort>(Vec(6.31, 262), module, FlitterModule::RES_INPUT));
        addInput(createInput<SmallSilverPort>(Vec(36.8, 262), module, FlitterModule::FTYPE_INPUT));
        addInput(createInput<SmallSilverPort>(Vec(6.31, 289), module, FlitterModule::INFLUENCE_INPUT));

        addOutput(createOutput<PurplePort>(Vec(33.8, 286), module, FlitterModule::ENV_OUT));
        addOutput(createOutput<PurplePort>(Vec(33.8, 313), module, FlitterModule::AUDIO_OUT + 0));
        addOutput(createOutput<PurplePort>(Vec(33.8, 340), module, FlitterModule::AUDIO_OUT + 1));

        addChild(createLightCentered<FlitterFrond1>(Vec(47.620, 149.798), module, FlitterModule::BUMP_LIGHT));
        addChild(createLightCentered<FlitterFrond2>(Vec(15.6, 176.226), module, FlitterModule::TYPE_LIGHT));
        addChild(createLightCentered<FlitterFrond3>(Vec(45.2, 206.957), module, FlitterModule::INFL_LIGHT));


        if (module) {

            //must be called 'logoPos'for all modules 
            Vec logoPos = Vec(((15.f * HP) / 2.f) - 12.5, 363.f);
            FlitterModule* module = dynamic_cast<FlitterModule*>(this->module);
            assert(module);
            #include "Theme/LogoChild.h"
        }

        
    }

    //give struct to menu containing panel options
    //#include "Theme/PanelList.h" 


    //this int switch works on my own so i hope it doesnt cause devs issues
    #include "Theme/int_switch_menuList.h"
    std::string envlab[3]{ "Positive", "Negative", "Influenced" };
    void appendContextMenu(Menu* menu) override {
        FlitterModule* module = dynamic_cast<FlitterModule*>(this->module);
        assert(module);
        menu->addChild(new MenuSeparator());
        Int_Switch_Menu* erl = createMenuItem<Int_Switch_Menu>("Envelope Range", RIGHT_ARROW);
        erl->module = module;
        erl->N = 3;
        erl->send = &module->Env_Range;
        erl->labels = envlab;
        menu->addChild(erl);
        //#include "Theme/CreatePanelMenu.h"
    }

    void step() override {
        if (module) {
            //change panel 
            //#include "Theme/UpdatePanel.h"
        }
        Widget::step();
    }

};

Model* modelFlitter = createModel<FlitterModule, FlitterPanelWidget>("Flitter_Filter");