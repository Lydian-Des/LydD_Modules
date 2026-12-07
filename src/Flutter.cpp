#include "plugin.hpp"
#include "Lydapi/LydEnvelope.h"
#define MODULE_NAME FlutterModule
#define PANEL "Flutter_panel.svg"
#define HP 4


using namespace LydD;

static const int maxPolyphony = 1;



struct FlutterModule : Module
{
    enum ParamIds {
        SHAPE_PARAM,
        RATE_PARAM,
        CURVE_PARAM,
        INFLUENCE_PARAM,
        LOOP_SWITCH,
        NUM_PARAMS
	};
    enum InputIds {
        SHAPE_INPUT,
        RATE_INPUT,
        CURVE_INPUT,
        INFLUENCE_INPUT,
        SYNC_INPUT,
        ENUMS(AUDIO_IN, 2),
        NUM_INPUTS
	};
    enum OutputIds {
        ENV_OUT,
        ENUMS(AUDIO_OUT, 2),
        NUM_OUTPUTS
	};
    enum LightIds {
        ENUMS(SHAPE_LIGHT, 3),
        ENUMS(BUTTER_LIGHT, 3),
        ENUMS(INFLU_LIGHT, 3),
        ENUMS(CURVE_LIGHT, 3),
        NUM_LIGHTS
    };

    #include "Theme/PanelVars.h"

    int loopCounter = 0;
    
    bool isinShape = false;
    bool isinRate = false;
    bool isinCurve = false;
    bool isinInflu = false;
    bool isinSync = false;
    bool isinL = false;
    bool isinR = false;
    bool looping = true;

    int infldir = 1;
    int Env_Range = 0;
    float Shape = 0.f;
    float Rate = 0.f;
    float Curve = 0.f;
    float Influence = 0.f;
    float Envel = 0.f;
    float Left = 0.f;
    float Right = 0.f;
    LydD::Envelope::Loopable_AR_Envelope<float> _flutter;
    LydD::Delay::FixedDelayLine<float, 220> _stereoize;
    rack::dsp::BooleanTrigger _sync;

    FlutterModule() {
        config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, NUM_LIGHTS);
        configParam(SHAPE_PARAM, 0.f, 1.f, 0.f, "Shape");
        configParam(RATE_PARAM, -4.f, 4.f, 0.f, "Rate");
        configParam(CURVE_PARAM, -1.f, 1.f, 0.f, "Curve");
        configParam(INFLUENCE_PARAM, -1.f, 1.f, 0.f, "Influence");
        configSwitch(LOOP_SWITCH, 0.f, 1.f, 1.f, "Looping");

        configInput(SHAPE_INPUT, "Shape");
        configInput(RATE_INPUT, "Rate");
        configInput(CURVE_INPUT, "Curve");
        configInput(INFLUENCE_INPUT, "Influence");
        configInput(SYNC_INPUT, "Sync");

        configInput(AUDIO_IN + 0, "Left Audio");
        configInput(AUDIO_IN + 1, "Right Audio");

        configOutput(ENV_OUT, "Envelope");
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
        isinShape = inputs[SHAPE_INPUT].isConnected();
        isinRate = inputs[RATE_INPUT].isConnected();
        isinCurve = inputs[CURVE_INPUT].isConnected();
        isinInflu = inputs[INFLUENCE_INPUT].isConnected();
        isinSync = inputs[SYNC_INPUT].isConnected();
        isinL = inputs[AUDIO_IN + 0].isConnected();
        isinR = inputs[AUDIO_IN + 1].isConnected();
    }
    void setParams(const ProcessArgs& args) {
        looping = params[LOOP_SWITCH].value;
        _flutter.set_loop_mode(looping);

        float shapar = lerp(0.01f, 0.99f, 0.f, 1.f, params[SHAPE_PARAM].value);
        float shain = isinShape ? inputs[SHAPE_INPUT].getVoltage(0) / 5.f : 0.f;
        Shape = clamp(shapar + shain, 0.01f, 0.99f);
        float ratpar = params[RATE_PARAM].value;
        float ratin = isinRate ? inputs[RATE_INPUT].getVoltage(0) : 0.f;
        float rfreq = VoltToFreq(ratpar + ratin, 0.f, 2.f);
        Rate = FreqToSec(rfreq, args.sampleRate);
        _flutter.setProportionalTime(Rate, Shape);

        float curpar =  params[CURVE_PARAM].value;
        float curin = isinCurve ? inputs[CURVE_INPUT].getVoltage(0) / 5.f : 0.f;
        Curve = rack::math::clamp(curpar + curin, -1.f, 1.f);
        float infpar = params[INFLUENCE_PARAM].value;
        float infin = isinInflu ? inputs[INFLUENCE_INPUT].getVoltage(0) / 5.f : 0.f;
        Influence = rack::math::clamp(infpar + infin, -1.f, 1.f);
        infldir = LydD::sgn(Influence);

    }
    void generateOutput(const ProcessArgs& args) {

        float syncs = isinSync ? inputs[SYNC_INPUT].getVoltage(0) : 0.f;
        bool ss = _sync.process(syncs > 0.1f);
        _flutter.trigger(ss, args.sampleTime);

        _flutter.process(args.sampleTime);
        Envel = _flutter.getEnvelope();

        float posinf = abs(Influence);
        float l = isinL ? inputs[AUDIO_IN + 0].getVoltage(0) : 0.f;
        float r = isinR ? inputs[AUDIO_IN + 1].getVoltage(0) : l;
        float envgain = Envel * posinf;

        switch (infldir) {
        default: {}
        case 1: {
            Envel = (1.f - posinf) + envgain;
            Envel = normalCurve(-1.f, 1.f, Envel, Curve);

            Left = l * Envel;
            Right = _stereoize.process(r * Envel);
            break;
        }
        case -1: {
            Envel = 1.f - envgain;
            Envel = normalCurve(-1.f, 1.f, Envel, -Curve);
            Left = l * Envel;
            Right = _stereoize.process(r * Envel);
            break;
        }
        }
        float gain = 1.f;
        switch (Env_Range) {
        case 0: {
            gain = Envel - 1.f; //negative envelope
            break;
        }
        case 1: {
            gain = Envel; //ducking (held high when envelope off)
            break;
        }
        case 2: {
            gain = Envel - 0.5f;
            break;
        }
        }

        outputs[ENV_OUT].setVoltage(gain * 10.f, 0);

        outputs[AUDIO_OUT + 0].setVoltage(Left, 0);
        outputs[AUDIO_OUT + 1].setVoltage(Right, 0);
    }

    void setLights() {
        lights[SHAPE_LIGHT + 0].setBrightness(Shape);
        lights[SHAPE_LIGHT + 1].setBrightness(0.f);
        lights[SHAPE_LIGHT + 2].setBrightness(1.f - Shape);
        lights[BUTTER_LIGHT + 0].setBrightness(Envel);
        lights[BUTTER_LIGHT + 1].setBrightness(0.f);
        lights[BUTTER_LIGHT + 2].setBrightness(Envel * 0.5f);
        lights[INFLU_LIGHT + 0].setBrightness(Influence * 0.5f);
        lights[INFLU_LIGHT + 1].setBrightness(0.f);
        lights[INFLU_LIGHT + 2].setBrightness(-Influence * 0.5f);
        lights[CURVE_LIGHT + 0].setBrightness(Curve * 0.5f);
        lights[CURVE_LIGHT + 1].setBrightness(0.f);
        lights[CURVE_LIGHT + 2].setBrightness(-Curve * 0.5f);

    }
    void onReset(const ResetEvent& e) override {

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
struct FlutterBy1 : TColorSVGLight {
    FlutterBy1() {
        this->setSvg(Svg::load(asset::plugin(pluginInstance, "res/Flutterbys/Butter1.svg")));
    }
};
struct FlutterBy2 : TColorSVGLight {
    FlutterBy2() {
        this->setSvg(Svg::load(asset::plugin(pluginInstance, "res/Flutterbys/Butter2.svg")));
    }
};
struct FlutterBy3 : TColorSVGLight {
    FlutterBy3() {
        this->setSvg(Svg::load(asset::plugin(pluginInstance, "res/Flutterbys/Butter3.svg")));
    }
};





struct FlutterPanelWidget : ModuleWidget {

    //include struct for logo here so it has modules name
    #include "Theme/LogoLight.h"
    std::string panel;

    FlutterPanelWidget(FlutterModule* module) {
        setModule(module);
        panel = PANEL;
        //set panel on init
        //#include "Theme/initChoosePanel.h"
        setPanel(APP->window->loadSvg(asset::plugin(pluginInstance, "res/Flutter_panel.svg")));

		addChild(createWidget<ScrewSilver>(Vec(1, 0)));
		//addChild(createWidget<ScrewSilver>(Vec(box.size.x - 30, 0)));
		//addChild(createWidget<ScrewSilver>(Vec(15, 365)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 16, 365)));

        addChild(createLightParam<VCVLightSlider<RedGreenBlueLight>>(Vec(3.7, 43.5), module, FlutterModule::SHAPE_PARAM, FlutterModule::SHAPE_LIGHT));
        addParam(createParam<PurpleKnob>(Vec(5.25, 131.72), module, FlutterModule::RATE_PARAM));
        addParam(createParam<SmallPurpleKnob>(Vec(31.95, 163.85), module, FlutterModule::CURVE_PARAM));
        addParam(createParam<SmallPurpleKnob>(Vec(6.36, 192.62), module, FlutterModule::INFLUENCE_PARAM));
        addParam(createParam<RectangularSwitch_2s>(Vec(38.81, 65.49), module, FlutterModule::LOOP_SWITCH));

        addInput(createInput<PurplePort>(Vec(3.31, 313), module, FlutterModule::AUDIO_IN + 0));
        addInput(createInput<PurplePort>(Vec(3.31, 340), module, FlutterModule::AUDIO_IN + 1));
        addInput(createInput<SmallSilverPort>(Vec(21.55, 231.76), module, FlutterModule::SHAPE_INPUT));
        addInput(createInput<SmallSilverPort>(Vec(6.31, 262), module, FlutterModule::RATE_INPUT));
        addInput(createInput<SmallSilverPort>(Vec(36.8, 262), module, FlutterModule::CURVE_INPUT));
        addInput(createInput<SmallSilverPort>(Vec(6.31, 289), module, FlutterModule::INFLUENCE_INPUT));
        addInput(createInput<SmallSilverPort>(Vec(40.13, 93.27), module, FlutterModule::SYNC_INPUT));

        addOutput(createOutput<PurplePort>(Vec(33.8, 286), module, FlutterModule::ENV_OUT));
        addOutput(createOutput<PurplePort>(Vec(33.8, 313), module, FlutterModule::AUDIO_OUT + 0));
        addOutput(createOutput<PurplePort>(Vec(33.8, 340), module, FlutterModule::AUDIO_OUT + 1));

        addChild(createLightCentered<FlutterBy1>(Vec(47.35, 134.98), module, FlutterModule::BUTTER_LIGHT));
        addChild(createLightCentered<FlutterBy2>(Vec(7.77, 188.45), module, FlutterModule::INFLU_LIGHT));
        addChild(createLightCentered<FlutterBy3>(Vec(37.42, 203.13), module, FlutterModule::CURVE_LIGHT));


        if (module) {

            //must be called 'logoPos'for all modules 
            Vec logoPos = Vec(((15.f * HP) / 2.f) - 12.5, 363.f);
            FlutterModule* module = dynamic_cast<FlutterModule*>(this->module);
            assert(module);
            #include "Theme/LogoChild.h"
        }

        
    }

    //give struct to menu containing panel options
    //#include "Theme/PanelList.h" 


    //this int switch works on my own so i hope it doesnt cause devs issues
    #include "Theme/int_switch_menuList.h"
    std::string envlab[3]{ "0 -> -10", "10 -> 0", "5 -> -5" };
    void appendContextMenu(Menu* menu) override {
        FlutterModule* module = dynamic_cast<FlutterModule*>(this->module);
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

Model* modelFlutter = createModel<FlutterModule, FlutterPanelWidget>("Flutter_EVCA");