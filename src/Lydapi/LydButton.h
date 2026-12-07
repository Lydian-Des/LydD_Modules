#pragma once
#include "rack.hpp"
#include <math.h>


namespace LydD {

//basic Buttons
//  NOTE::: types can be the same
    //increments value wrapped by limit each time pressed( press > 1)
    template<typename T = float, typename B = bool, typename I = int>
    void incrementButton(T press, B* set, I limit, I* value) {
        I Zmask = 0;
        I mask = 1;
        I val = *value;
        //while the button isnt being pressed, set is 'false'
        B preset = *set;
        *set = ifelse(press < mask, Zmask, mask);
        //at the moment the button is pressed, preset != set, specifically preset==0 < set==1
        val = ifelse(preset < *set, val + mask, val);
        val = fmod(val, limit);
        *value = val;
    }
    //returns set == true (1) on the frame the button is pressed( press > 1)  
    template<typename T = float, typename B= bool>
    void momentButton(T press, B* set, B* reset) {
        B Zmask = 0;
        B mask = 1;
        B preset = *reset;
        *reset = ifelse(press < mask, Zmask, mask);
        //at the moment the button is pressed, preset != reset, specifically preset==0 < reset==1
        *set = ifelse(preset < *reset, mask, Zmask);
    }
    //returns set != set(latching behavior) each time pressed(press > 1)
    template<typename T = float, typename B = bool>
    void latchButton(T press, B* set, B* reset) {
        B Zmask = 0;
        B mask = 1;
        B preset = *reset;
        *reset = ifelse(press < mask, Zmask, mask);
        //tap wil trigger once each time press rises
        B tap = ifelse(preset < *reset, mask, Zmask);
        //if tap ==1 , if set ==0 -> set = 1 ,elseif set == 1 ->set = 0
        B flip = fmod(*set + 1, (T)2);
        *set = ifelse(tap == mask, flip, *set);
    }

}
