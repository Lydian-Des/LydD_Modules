#include "LydComponent.h"


namespace LydD {
namespace Components {
    using namespace rack;
    Plugin* plugInst;
    void setPlugin(Plugin* p) {
        plugInst = p;
    }
       
    void HSLtoRGB(float h, float s, float l, float* r, float* g, float* b)
    {
        if (h > 360.f) h -= 360.f;
        float c = (1 - abs(2.f * l - 1)) * s;
        float _h = h / 60.f;
        float x = c * (1 - abs(fmod(_h, 2) - 1));
        float m = l - (c / 2.f);
        float R1 = 0;
        float G1 = 0;
        float B1 = 0;
        if (_h >= 0 && _h < 1)
        {
            R1 = c;
            G1 = x;
            B1 = 0;
        }
        else if (_h >= 1 && _h < 2)
        {
            R1 = x;
            G1 = c;
            B1 = 0;
        }
        else if (_h >= 2 && _h < 3)
        {
            R1 = 0;
            G1 = c;
            B1 = x;
        }
        else if (_h >= 3 && _h < 4)
        {
            R1 = 0;
            G1 = x;
            B1 = c;
        }
        else if (_h >= 4 && _h < 5)
        {
            R1 = x;
            G1 = 0;
            B1 = c;
        }
        else if (_h >= 5 && _h < 6)
        {
            R1 = c;
            G1 = 0;
            B1 = x;
        }
        *r = (R1 + m) * 255;
        *g = (G1 + m) * 255;
        *b = (B1 + m) * 255;
    }

    NVGcolor getNVGColor(unsigned int c) {
        return nvgRGBA(
            (c) & 0xFF,
            (c >> 8) & 0xFF,
            (c >> 16) & 0xFF,
            (c >> 24) & 0xFF);

    }
               
    PurpleKnob::PurpleKnob() {
        setSvg(Svg::load(asset::plugin(plugInst, "res/components/Knobs/PurpleKnob.svg")));
        bg->setSvg(Svg::load(asset::plugin(plugInst, "res/components/Knobs/PurpleKnob_bg.svg")));
    }

    BigPurpleKnob::BigPurpleKnob() {
        setSvg(Svg::load(asset::plugin(plugInst, "res/components/Knobs/BigPurpleKnob.svg")));
        bg->setSvg(Svg::load(asset::plugin(plugInst, "res/components/Knobs/BigPurpleKnob_bg.svg")));
    }

    LargePurpleKnob::LargePurpleKnob() {
        setSvg(Svg::load(asset::plugin(plugInst, "res/components/Knobs/LargePurpleKnob.svg")));
        bg->setSvg(Svg::load(asset::plugin(plugInst, "res/components/Knobs/LargePurpleKnob_bg.svg")));
    }

    HugePurpleKnob::HugePurpleKnob() {
        setSvg(Svg::load(asset::plugin(plugInst, "res/components/Knobs/HugePurpleKnob.svg")));
        bg->setSvg(Svg::load(asset::plugin(plugInst, "res/components/Knobs/HugePurpleKnob_bg.svg")));
    }

    SmallPurpleKnob::SmallPurpleKnob() {
        setSvg(Svg::load(asset::plugin(plugInst, "res/components/Knobs/SmallPurpleKnob.svg")));
        bg->setSvg(Svg::load(asset::plugin(plugInst, "res/components/Knobs/SmallPurpleKnob_bg.svg")));
    }

    ScrewPot::ScrewPot() {
        setSvg(Svg::load(asset::plugin(plugInst, "res/components/Knobs/ScrewPot.svg")));
        bg->setSvg(Svg::load(asset::plugin(plugInst, "res/components/Knobs/ScrewPot_bg.svg")));
    }
    


    PurplePort::PurplePort() {
        setSvg(Svg::load(asset::plugin(plugInst, "res/components/Jacks/PurpleJack23px.svg")));
    }

    SmallSilverPort::SmallSilverPort() {
        setSvg(Svg::load(asset::plugin(plugInst, "res/components/Jacks/SmallSilverJack16px.svg")));
    }

    PurpleSwitch::PurpleSwitch() {
        addFrame(Svg::load(asset::plugin(plugInst, "res/components/Switches/PurpleSwitch_0.svg")));
        addFrame(Svg::load(asset::plugin(plugInst, "res/components/Switches/PurpleSwitch_1.svg")));
        addFrame(Svg::load(asset::plugin(plugInst, "res/components/Switches/PurpleSwitch_2.svg")));
    }

    PurpleSwitch_2up::PurpleSwitch_2up() {
        addFrame(Svg::load(asset::plugin(plugInst, "res/components/Switches/PurpleSwitch_1.svg")));
        addFrame(Svg::load(asset::plugin(plugInst, "res/components/Switches/PurpleSwitch_2.svg")));
    }


    PurpleSwitch_2dn::PurpleSwitch_2dn() {
        addFrame(Svg::load(asset::plugin(plugInst, "res/components/Switches/PurpleSwitch_1.svg")));
        addFrame(Svg::load(asset::plugin(plugInst, "res/components/Switches/PurpleSwitch_0.svg")));
    }

    PurpleSwitch_H::PurpleSwitch_H() {
        addFrame(Svg::load(asset::plugin(plugInst, "res/components/Switches/PurpleSwitchHorz_0.svg")));
        addFrame(Svg::load(asset::plugin(plugInst, "res/components/Switches/PurpleSwitchHorz_1.svg")));
        addFrame(Svg::load(asset::plugin(plugInst, "res/components/Switches/PurpleSwitchHorz_2.svg")));
    }

    RectangularSwitch::RectangularSwitch() {
        addFrame(Svg::load(asset::plugin(plugInst, "res/components/Switches/RectSwitch_0.svg")));
        addFrame(Svg::load(asset::plugin(plugInst, "res/components/Switches/RectSwitch_1.svg")));
        addFrame(Svg::load(asset::plugin(plugInst, "res/components/Switches/RectSwitch_2.svg")));
    }

    RectangularSwitch_2s::RectangularSwitch_2s() {
        addFrame(Svg::load(asset::plugin(plugInst, "res/components/Switches/RectSwitch_0.svg")));
        addFrame(Svg::load(asset::plugin(plugInst, "res/components/Switches/RectSwitch_2.svg")));
    }

    RectangularSwitch_H::RectangularSwitch_H() {
        addFrame(Svg::load(asset::plugin(plugInst, "res/components/Switches/RectSwitchHorz_0.svg")));
        addFrame(Svg::load(asset::plugin(plugInst, "res/components/Switches/RectSwitchHorz_1.svg")));
        addFrame(Svg::load(asset::plugin(plugInst, "res/components/Switches/RectSwitchHorz_2.svg")));
    }

    RectangularSwitch_2s_H::RectangularSwitch_2s_H() {
        addFrame(Svg::load(asset::plugin(plugInst, "res/components/Switches/RectSwitchHorz_0.svg")));
        addFrame(Svg::load(asset::plugin(plugInst, "res/components/Switches/RectSwitchHorz_2.svg")));
    }
     
    BigButton::BigButton() {
        momentary = true;
        addFrame(Svg::load(asset::plugin(plugInst, "res/components/Buttons/BigButton_0.svg")));
        addFrame(Svg::load(asset::plugin(plugInst, "res/components/Buttons/BigButton_1.svg")));
    }

    LilButton::LilButton() {
        momentary = true;
        addFrame(Svg::load(asset::plugin(plugInst, "res/components/Buttons/LilButton_0.svg")));
        addFrame(Svg::load(asset::plugin(plugInst, "res/components/Buttons/LilButton_1.svg")));
    }

    TinyButton::TinyButton() {
        momentary = true;
        addFrame(Svg::load(asset::plugin(plugInst, "res/components/Buttons/TinyButton_0.svg")));
        addFrame(Svg::load(asset::plugin(plugInst, "res/components/Buttons/TinyButton_1.svg")));
    }

    //*********** LIGHTS ************//

    //lights for buttons
    BigButtonLight::BigButtonLight() {
        this->setSvg(Svg::load(asset::plugin(plugInst, "res/components/Buttons/BigButtonLight.svg")));
    }
    
    LilButtonLight::LilButtonLight() {
        this->setSvg(Svg::load(asset::plugin(plugInst, "res/components/Buttons/LilButtonLight.svg")));
    }

    TinyButtonLight::TinyButtonLight() {
        this->setSvg(Svg::load(asset::plugin(plugInst, "res/components/Buttons/TinyButtonLight.svg")));
    }
}
}
