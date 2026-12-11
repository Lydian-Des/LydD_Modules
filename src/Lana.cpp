#include "plugin.hpp"
#include "LogicBlock.h"
#define MODULE_NAME LanaModule
#define PANEL "Lana_panel.svg"
#define HP 8

using namespace LydD;

static const int maxPolyphony = 1;

static rack::simd::float_4 Zero{ 0.f };
static rack::simd::float_4 One{ 1.f };

struct LanaModule : Module
{
    enum ParamIds {
        ENUMS(IGNORE_BUTTON, 4),
        ENUMS(RESET_BUTTON, 4),
        NUM_PARAMS
	};
    enum InputIds {
        ENUMS(LETTERS_INPUT, 8),
        ENUMS(IGNORE_BUTTON_INPUT, 4),
        ENUMS(RESET_BUTTON_INPUT, 4),
        NUM_INPUTS
	};
    enum OutputIds {

        ENUMS(ANDS_OUTPUT, 4),
        ENUMS(XORS_OUTPUT, 4),
        ENUMS(NANDS_OUTPUT, 4),
        ENUMS(NORS_OUTPUT, 4),
        ENUMS(NOTS_OUTPUT, 4),
        ENUMS(FLIPFLOPS_OUTPUT, 4),
        NUM_OUTPUTS
	};
    enum LightIds {
        ENUMS(AND_LIGHTS, 4),
        ENUMS(XOR_LIGHTS, 4),
        ENUMS(NAND_LIGHTS, 4),
        ENUMS(NOR_LIGHTS, 4),
        ENUMS(NOT_LIGHTS, 4),
        ENUMS(FLOP_LIGHTS, 4),
        ENUMS(IGNORE_BUTTON_LIGHT, 3 * 4),
        ENUMS(RESET_BUTTON_LIGHT, 3 * 4),
        NUM_LIGHTS
    };

    logicBlock blocks[4];

    #include "Theme/PanelVars.h"

    LanaModule() {
        config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, NUM_LIGHTS);
   
        std::string letters[8] = { "A - ", "B - ", "C - ", "D - ", "E - ", "F - ", "G - ", "H - " };
        for (int i = 0; i < 8; ++i) {
            std::string num = std::to_string((i / 2) + 1);
            configInput(LETTERS_INPUT + i, letters[i] + num);
        }
        for (int j = 0; j < 4; ++j) {
            std::string num = std::to_string(j + 1);
            configInput(IGNORE_BUTTON_INPUT + j, "Ignore Gates - " + num);
            configInput(RESET_BUTTON_INPUT + j, "Reset Flops - " + num);
            configOutput(ANDS_OUTPUT + j, "And - " + num);
            configOutput(XORS_OUTPUT + j, "Xor - " + num);
            configOutput(NANDS_OUTPUT + j, "Nand - " + num);
            configOutput(NORS_OUTPUT + j, "Nor - " + num);
            configOutput(NOTS_OUTPUT + j, "Not - " + num);
            configOutput(FLIPFLOPS_OUTPUT + j, "FlipFlop - " + num);

        }
        #include "Theme/setDefaultInit.h"
    }

    int currentPolyphony = 1;
    int currentBanks = 1;
    int loopCounter = 0;
    float Volt_ins[8];
    bool is_ins[8]{ false };
    bool isinIg[4]{ false };
    bool isinRe[4]{ false };
    bool ignores[4]{ false };
    bool ig_res[4]{ false };
    bool resets[4]{ false };
    bool re_res[4]{ false };

    void process(const ProcessArgs& args) override {

      
    
        if (loopCounter % 8 == 0) {
            checkInputs(args);         
        }
        if (loopCounter % 16 == 0) {
            Lights(args);
        }
        generateOutput(args);

        
        loopCounter++;
        if (loopCounter % 2520 == 0) {
            loopCounter = 0;
        }
    }

    void checkInputs(const ProcessArgs& args) {
        for (int o = ANDS_OUTPUT + 0; o != NUM_OUTPUTS; ++o) {
            outputs[o].setChannels(1);
        }

        for (int i = 0; i < 8; ++i) {
            is_ins[i] = inputs[LETTERS_INPUT + (i)].isConnected();
        }
        for (int i = 0; i < 4; ++i) {
            isinIg[i] = inputs[IGNORE_BUTTON_INPUT + i].isConnected();
            isinRe[i] = inputs[RESET_BUTTON_INPUT + i].isConnected();
        } 
    }
    void Lights(const ProcessArgs& args) {

        for (int i = 0; i < 4; ++i) {
            lights[AND_LIGHTS + i].setBrightness(blocks[i].getAnd());
            lights[XOR_LIGHTS + i].setBrightness(blocks[i].getXor());
            lights[NAND_LIGHTS + i].setBrightness(blocks[i].getNand());
            lights[NOR_LIGHTS + i].setBrightness(blocks[i].getNor());
            lights[NOT_LIGHTS + i].setBrightness(blocks[i].getNot1());
            lights[FLOP_LIGHTS + i].setBrightness(blocks[i].getFlop2());

            int rgbst = i * 3;
            lights[IGNORE_BUTTON_LIGHT + rgbst].setBrightness(ignores[i]);
            lights[IGNORE_BUTTON_LIGHT + rgbst + 2].setBrightness(ignores[i]);

            lights[RESET_BUTTON_LIGHT + rgbst].setBrightness(resets[i]);
            lights[RESET_BUTTON_LIGHT + rgbst + 2].setBrightness(resets[i]);
        }
    }

    void generateOutput(const ProcessArgs& args) {

        for (int i = 0; i < 4; ++i) {
            bool ignor = params[IGNORE_BUTTON + i].value >= 1.f;
            bool ignorin = ((isinIg[i]) ? inputs[IGNORE_BUTTON_INPUT + i].getVoltage(0) >= 1.f : false);
            ignores[i] = ignor || ignorin;
           
            bool flopr = params[RESET_BUTTON + i].value >= 1.f;
            flopr |= (isinRe[i]) ? inputs[RESET_BUTTON_INPUT + i].getVoltage(0) >= 1.f : false;
            momentButton(flopr, &resets[i], &re_res[i]);
        }

        float pre_volts[8];
        pre_volts[0] = (is_ins[0]) ? inputs[LETTERS_INPUT + 0].getVoltage(0) : 0.f;
        pre_volts[1] = (is_ins[1]) ? inputs[LETTERS_INPUT + 1].getVoltage(0) : 0.f;
        Volt_ins[0] = (ignores[0]) ? Volt_ins[0] : pre_volts[0];
        Volt_ins[1] = (ignores[0]) ? Volt_ins[1] : pre_volts[1];
        for (int i = 2; i < 8; i += 2) {
            int b = i / 2;
            //if is no input set Volt to FLOP of block before
            pre_volts[i] = (is_ins[i]) ? inputs[LETTERS_INPUT + i].getVoltage(0) : blocks[b -1].getFlop1();
            pre_volts[i+1] = (is_ins[i+1]) ? inputs[LETTERS_INPUT + (i + 1)].getVoltage(0) : blocks[b - 1].getFlop2();
            Volt_ins[i] = (ignores[b]) ? Volt_ins[i] : pre_volts[i];
            Volt_ins[i+1] = (ignores[b]) ? Volt_ins[i+1] : pre_volts[i+1];
                
        }

        blocks[0].AnB(Volt_ins[0], Volt_ins[1]);
        blocks[0].process();
        for (int i = 1; i < 4; ++i) {
            int evenindex = i * 2;
            logicBlock* pairBlock = nullptr;
            //if A is connected but B isnt, process with previous pair
            if ((is_ins[evenindex ]) && !(is_ins[evenindex + 1])) pairBlock = &blocks[i - 1];
            //otherwise it will only process from the given ins (ignorable)
            blocks[i].AnB(Volt_ins[evenindex], Volt_ins[evenindex + 1]);
            blocks[i].processPair(pairBlock);
        }
        for (int i = 0; i < 4; ++i) {
            if (resets[i]) {
                blocks[i].kill_flop();
            }
        }

        for (int i = 0; i < 4; ++i) {
            outputs[ANDS_OUTPUT + i].setVoltage(blocks[i].getAnd() * 10.f, 0);
            outputs[XORS_OUTPUT + i].setVoltage(blocks[i].getXor() * 10.f, 0);
            outputs[NANDS_OUTPUT + i].setVoltage(blocks[i].getNand() * 10.f, 0);
            outputs[NORS_OUTPUT + i].setVoltage(blocks[i].getNor() * 10.f, 0);
            outputs[NOTS_OUTPUT + i].setVoltage(blocks[i].getNot1() * 10.f, 0);
            outputs[FLIPFLOPS_OUTPUT + i].setVoltage(blocks[i].getFlop2() * 10.f, 0);
        }
    }

    void onReset(const ResetEvent& e) override {

        loopCounter = 0;
        for (int i = 1; i < 4; ++i) {
            blocks[i].reset();
        }
        Module::onReset(e);
    }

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

struct LightGlyph : SvgLight {
    LightGlyph() {

    }
    void drawHalo(const DrawArgs& args) override {
        NVGcolor colour = this->color;
        //change light color based on current modules current panel style
        ModuleWidget* parent = dynamic_cast<ModuleWidget*>(this->getParent());
        if (parent) {
            LanaModule* pmod = dynamic_cast<LanaModule*>(parent->module);
            if (pmod) {
                if (pmod->currPanel == 5) {
                    colour = rack::color::RED;
                    colour.a *= this->color.a;
                }
                if (pmod->currPanel == 4) {
                    colour = rack::color::BLUE;
                    colour.a *= this->color.a;
                }
            }
        }
        this->color = colour;
        LightWidget::drawHalo(args);
    }
    void drawLight(const DrawArgs& args) override {
        //nvgGlobalCompositeBlendFunc(args.vg, NVG_ONE_MINUS_DST_COLOR, NVG_ONE);
        if (!sw->svg) return;
        NVGcolor colour = this->color;
        ModuleWidget* parent = dynamic_cast<ModuleWidget*>(this->getParent());
        if (parent) {
            LanaModule* pmod = dynamic_cast<LanaModule*>(parent->module);
            if (pmod) {
                if (pmod->currPanel == 5) {
                    colour = rack::color::RED;
                    colour.a = this->color.a;
                }
                if (pmod->currPanel == 4) {
                    colour = rack::color::BLUE;
                    colour.a = this->color.a;
                }
            }
        }
        for (auto s = sw->svg->handle->shapes; s; s = s->next) {

            for (auto p = s->paths; p; p = p->next) {
                nvgBeginPath(args.vg);
                nvgFillColor(args.vg, colour);
                nvgMoveTo(args.vg, p->pts[0], p->pts[1]);
                for (auto i = 0; i < p->npts - 1; i += 3) {
                    float* path = &p->pts[i * 2];
                    nvgBezierTo(args.vg, path[2], path[3], path[4], path[5], path[6], path[7]);
                }
                if (p->closed)
                    nvgLineTo(args.vg, p->pts[0], p->pts[1]);
                if (s->fill.type)
                    nvgFill(args.vg);
            }
        }
        // LightWidget::drawLight(args);
    }
};

struct ANDLight : LightGlyph {
    ANDLight() {
        this->setSvg(Svg::load(asset::plugin(pluginInstance, "res/Logic_Glyphs/AND-G.svg")));
        auto s = this->sw->svg->handle->shapes;
        this->addBaseColor(getNVGColor(s->fill.color));
    }
   
};
struct XORLight : LightGlyph {
    XORLight() {
        this->setSvg(Svg::load(asset::plugin(pluginInstance, "res/Logic_Glyphs/XOR-G.svg")));
        auto s = this->sw->svg->handle->shapes;
        this->addBaseColor(getNVGColor(s->fill.color));
    }

};
struct NANDLight : LightGlyph {
    NANDLight() {
        this->setSvg(Svg::load(asset::plugin(pluginInstance, "res/Logic_Glyphs/NAND-G.svg")));
        auto s = this->sw->svg->handle->shapes;
        this->addBaseColor(getNVGColor(s->fill.color));
    }
    
};
struct NORLight : LightGlyph {
    NORLight() {
        this->setSvg(Svg::load(asset::plugin(pluginInstance, "res/Logic_Glyphs/NOR-G.svg")));
        auto s = this->sw->svg->handle->shapes;
        this->addBaseColor(getNVGColor(s->fill.color));
    }

};

struct NOTLight : LightGlyph {
    NOTLight() {
        this->setSvg(Svg::load(asset::plugin(pluginInstance, "res/Logic_Glyphs/NOT-G.svg")));
        auto s = this->sw->svg->handle->shapes;
        this->addBaseColor(getNVGColor(s->fill.color));
    }

};

struct FLOPLight : LightGlyph {
    FLOPLight() {
        this->setSvg(Svg::load(asset::plugin(pluginInstance, "res/Logic_Glyphs/FLOP-G.svg")));
        auto s = this->sw->svg->handle->shapes;
        this->addBaseColor(getNVGColor(s->fill.color));
    }

};


struct LanaPanelWidget : ModuleWidget {

    #include "Theme/LogoLight.h"
    
    std::string panel;

    LanaPanelWidget(LanaModule* module) {
        setModule(module);
		
        panel = PANEL;
        //set panel on init
        #include "Theme/initChoosePanel.h"

		addChild(createWidget<ScrewSilver>(Vec(15, 0)));
		//addChild(createWidget<ScrewSilver>(Vec(box.size.x - 30, 0)));
		//addChild(createWidget<ScrewSilver>(Vec(15, 365)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 30, 365)));

        float inLaneX = 9;
        float row1inY = 52;
        float row2inY = 83;

        float andLaneX = 38;
        float orLaneX = 62.5;
        float notLaneX = 87;
        float row1outY = 52;
        float row2outY = 83;
        float laneYdist = 83.333;

        float AglyphLaneX = 58.706;
        float OglyphLaneX = 84.56;
        float NglyphLaneX = 111.936;
        float glyphRow1Y = 78.25;
        float glyphRow2Y = 108.896;

        float BignoX = 13.5;
        float ButlaneY = 30.0;
        float IignoX = 34.0;
        float BflopX = 67.5;
        float IflopX = 88;


        for (int i = 0; i < 8; i += 2) {
            addInput(createInput<PurplePort>(Vec(inLaneX, row1inY + (laneYdist * (i / 2))), module, LanaModule::LETTERS_INPUT + i));
            addInput(createInput<PurplePort>(Vec(inLaneX, row2inY + (laneYdist * (i / 2))), module, LanaModule::LETTERS_INPUT + i + 1));
        }
        for (int i = 0; i < 4; ++i) {
            
            addInput(createInput<SmallSilverPort>(Vec(IignoX, ButlaneY + (i * laneYdist)), module, LanaModule::IGNORE_BUTTON_INPUT + i));
            addInput(createInput<SmallSilverPort>(Vec(IflopX, ButlaneY + (i * laneYdist)), module, LanaModule::RESET_BUTTON_INPUT + i));
            addParam(createParam<TinyButton>(Vec(BignoX, ButlaneY + (i * laneYdist)), module, LanaModule::IGNORE_BUTTON + i));
            addParam(createParam<TinyButton>(Vec(BflopX, ButlaneY + (i * laneYdist)), module, LanaModule::RESET_BUTTON + i));
            
            addChild(createLight<TinyButtonLight>(Vec(BignoX, ButlaneY + (i * laneYdist)), module, LanaModule::IGNORE_BUTTON_LIGHT + (i * 3)));
            addChild(createLight<TinyButtonLight>(Vec(BflopX, ButlaneY + (i * laneYdist)), module, LanaModule::RESET_BUTTON_LIGHT + (i * 3)));
            addChild(createLightCentered<ANDLight>(Vec(AglyphLaneX, glyphRow1Y + (i * laneYdist)), module, LanaModule::AND_LIGHTS + i));
            addChild(createLightCentered<XORLight>(Vec(OglyphLaneX, glyphRow1Y + (i * laneYdist)), module, LanaModule::XOR_LIGHTS + i));
            addChild(createLightCentered<NANDLight>(Vec(AglyphLaneX, glyphRow2Y + (i * laneYdist)), module, LanaModule::NAND_LIGHTS + i));
            addChild(createLightCentered<NORLight>(Vec(OglyphLaneX, glyphRow2Y + (i * laneYdist)), module, LanaModule::NOR_LIGHTS + i));
            addChild(createLightCentered<NOTLight>(Vec(NglyphLaneX, glyphRow1Y + (i * laneYdist)), module, LanaModule::NOT_LIGHTS + i));
            addChild(createLightCentered<FLOPLight>(Vec(NglyphLaneX, glyphRow2Y + (i * laneYdist)), module, LanaModule::FLOP_LIGHTS + i));

            addOutput(createOutput<PurplePort>(Vec(andLaneX, row1outY + (i * laneYdist)), module, LanaModule::ANDS_OUTPUT + i));
            addOutput(createOutput<PurplePort>(Vec(orLaneX, row1outY + (i * laneYdist)), module, LanaModule::XORS_OUTPUT + i));
            addOutput(createOutput<PurplePort>(Vec(andLaneX, row2outY + (i * laneYdist)), module, LanaModule::NANDS_OUTPUT + i));
            addOutput(createOutput<PurplePort>(Vec(orLaneX, row2outY + (i * laneYdist)), module, LanaModule::NORS_OUTPUT + i));
            addOutput(createOutput<PurplePort>(Vec(notLaneX, row1outY + (i * laneYdist)), module, LanaModule::NOTS_OUTPUT + i));
            addOutput(createOutput<PurplePort>(Vec(notLaneX, row2outY + (i * laneYdist)), module, LanaModule::FLIPFLOPS_OUTPUT + i));
        }

        if (module) {

            //must be called 'logoPos'for all modules
            Vec logoPos = Vec(((15.f * HP) / 4.f) - 12.5, 363.f);
            LanaModule* module = dynamic_cast<LanaModule*>(this->module);
            assert(module);
            #include "Theme/LogoChild.h" 
        }
    }

    //give struct to menu containing panel options
    #include "Theme/PanelList.h" 

    void appendContextMenu(Menu* menu) override {
        LanaModule* module = dynamic_cast<LanaModule*>(this->module);
        assert(module);

        #include "Theme/CreatePanelMenu.h"
    }

    void step() override {
        if (module) {
            //change panel --this one stilll needs the actual colors applied
            #include "Theme/UpdatePanel.h"
        }
        Widget::step();
    }

};

Model* modelLana = createModel<LanaModule, LanaPanelWidget>("Lana-Logic");