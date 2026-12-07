#pragma once
#include "rack.hpp"


namespace LydD {
namespace Components {
    using namespace rack;
    extern Plugin* plugInst;

    //set by plugin.h(.c) itself during init
    void setPlugin(Plugin* p);

    void HSLtoRGB(float h, float s, float l, float* r, float* g, float* b);

    NVGcolor getNVGColor(unsigned int c);
    struct PurpleKnob : rack::componentlibrary::RoundKnob {
        PurpleKnob();
    };
    struct BigPurpleKnob : rack::componentlibrary::RoundKnob {
        BigPurpleKnob();
    };
    struct LargePurpleKnob : rack::componentlibrary::RoundKnob {
        LargePurpleKnob();
    };
    struct HugePurpleKnob : rack::componentlibrary::RoundKnob {
        HugePurpleKnob();
    };
    struct SmallPurpleKnob : rack::componentlibrary::RoundKnob {
        SmallPurpleKnob();
    };
    struct ScrewPot : rack::componentlibrary::RoundKnob {
        ScrewPot();
    };

    struct PurpleSwitch : app::SvgSwitch {
        PurpleSwitch();
    };

    struct PurpleSwitch_2up : app::SvgSwitch {
        PurpleSwitch_2up();
    };

    struct PurpleSwitch_2dn : app::SvgSwitch {
        PurpleSwitch_2dn();
    };

    struct PurpleSwitch_H : app::SvgSwitch {
        PurpleSwitch_H();
    };

    struct RectangularSwitch : app::SvgSwitch {
        RectangularSwitch();
    };

    struct RectangularSwitch_2s : app::SvgSwitch {
        RectangularSwitch_2s();
    };

    struct RectangularSwitch_H : app::SvgSwitch {
        RectangularSwitch_H();
    };

    struct RectangularSwitch_2s_H : app::SvgSwitch {
        RectangularSwitch_2s_H();
    };
    
    struct PurplePort : app::SvgPort {
        PurplePort();
    };
    struct SmallSilverPort : app::SvgPort {
        SmallSilverPort();
    };

    struct BigButton : app::SvgSwitch {
        BigButton();
    };

    struct LilButton : app::SvgSwitch {
        LilButton();
    };
    struct TinyButton : app::SvgSwitch {
        TinyButton();
    };


    //*********** LIGHTS ************//




    //createLight<ColorSVGLight<RedGreenBlueLight>>??
    // TEMPLATING THIS BROKE IT AND IDK WHY
    //template<typename TBase = RedGreenBlueLight>
    struct TColorSVGLight : TSvgLight<RedGreenBlueLight> {
        TColorSVGLight() {
            this->setSvg(Svg::load(asset::plugin(plugInst, "res/Logo.svg"))); //load logo by defult lol
        }
        void draw(const DrawArgs& args) override {}
        void drawLayer(const DrawArgs& args, int layer) override {
            if (layer == 1) {

                if (!sw->svg)
                    return;

                if (module) {

                    for (auto s = sw->svg->handle->shapes; s; s = s->next) {
                        s->fill.color = ((int)(color.a * 255) << 24) + (((int)(color.b * 255)) << 16) + (((int)(color.g * 255)) << 8) + (int)(color.r * 255);
                        s->fill.type = NSVG_PAINT_COLOR;
                    }

                    nvgGlobalCompositeBlendFunc(args.vg, NVG_ONE, NVG_ONE_MINUS_SRC_ALPHA);
                    svgDraw(args.vg, sw->svg->handle);
                }
            }
            Widget::drawLayer(args, layer);
        }
        void drawHalo(const DrawArgs& args) override {
            //dont for now
        }
    };
    //using ColorSVGLight = TColorSVGLight<>;
    struct TColorSVGLight_Stroke : TColorSVGLight {
        TColorSVGLight_Stroke() {
            this->setSvg(Svg::load(asset::plugin(plugInst, "res/Logo.svg"))); //load logo by defult lol
        }
        void draw(const DrawArgs& args) override {}
        void drawLayer(const DrawArgs& args, int layer) override {
            if (layer == 1) {

                if (!sw->svg)
                    return;

                if (module) {

                    for (auto s = sw->svg->handle->shapes; s; s = s->next) {
                        s->stroke.color = ((int)(color.a * 255) << 24) + (((int)(color.b * 255)) << 16) + (((int)(color.g * 255)) << 8) + (int)(color.r * 255);
                        s->stroke.type = NSVG_PAINT_COLOR;
                    }

                    nvgGlobalCompositeBlendFunc(args.vg, NVG_ONE, NVG_ONE_MINUS_SRC_ALPHA);
                    svgDraw(args.vg, sw->svg->handle);
                }
            }
            Widget::drawLayer(args, layer);
        }
        void drawHalo(const DrawArgs& args) override {
            //dont for now
        }
    };

    //lights for buttons
    struct BigButtonLight : Components::TColorSVGLight {
        BigButtonLight();
    };

    struct LilButtonLight : Components::TColorSVGLight {
        LilButtonLight();
    };

    struct TinyButtonLight : Components::TColorSVGLight {
        TinyButtonLight();
    };

}
}
