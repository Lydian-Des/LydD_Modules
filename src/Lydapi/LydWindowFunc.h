#pragma once
#include <array>
#include <algorithm>

namespace LydD {
namespace Windower {

    //in & out must be same count, window must be at least count
    template <typename T = float>
    void applyWindowtoBlock(T* in, T* out, float* window, size_t count) {
        int i = 0;
        for (T a : out) {
            a = in[i] * window[i];
            ++i;
        }
    }

    enum class Window_Types {
        HANN,
        CURVED_HANN,
        SIGMOID,
        NUM_WINDOWS
    };
    //turns array index into phase from 0-1 
    template<typename T = float>
    T index_to_phase(int idx, int length) {
        return T(idx) / T(length - 1);
    }
    template<typename T = float>
    T Hann_Window(T time, T* window = nullptr) {
        T shape = 0.5f * (1.f - rack::simd::cos(_2_PI * time));
        if (window) *window *= shape;
        return shape;
    }
    template<typename T = float>
    T Curved_Hann_Window(T time, T cur, T* window = nullptr) {
        T ret = Hann_Window(time);
        T shape = normalCurve(0.f, 1.f, ret, cur);
        if (window) *window *= shape;
        return shape;
    }
    //sigmoid goes between -1 & 1 from -5 - +5 input
    //must run that and then run back in one window
    //euler approx doesnt like negatives so extra wrapping must also happen
    //and then reflection for the upper halves
    //smoosh and reflect from -5 <-> 0 and flip where it should be positive
    template<typename T = float>
    T Sigmoid_Window(T x, T cur, T* window = nullptr) {
        float xprep = x * 20.f - 5.f;
        bool ishi = xprep > 5.f;
        float xflip = ishi ? 5.f - (xprep - 5.f) : xprep;
        bool ispos = xflip > 0.f;
        float xfit = ispos ? -xflip : xflip;
        float sig = 1.f / (1.f + EulerToPower(-xfit));
        float sigfit = ispos ? 0.5f + (0.5f - sig) : sig;
        float shape = normalCurve(-1.f, 1.f, sigfit, cur);
        if (window) *window *= shape;
        return shape;
    }

    //storage and generator for window functions to multiply in (window is range 0 - 1)
    //will expand to more window types
    template<typename T = float, size_t S = 2048>
    struct WindowArray {
        static const int SI = S;
        std::array<float, S> Window;
        std::array<T, S> Output;
        void clearOutput() {
            for (int i = 0; i < int(S); ++i) {
                Output[i] = T(0.f);
            }
        }
        void clearWindow() {
            std::memset(&Window[0], 0, sizeof(float) * S);
        }
        void clear() {
            clearWindow();
            clearOutput();
        }

        void generateWindow(Window_Types wind, float curve = 0.f) {
            switch (wind) {
            default: {}
            case Window_Types::NUM_WINDOWS: {}
            case Window_Types::HANN: {
                for (int h = 0; h < SI; ++h) {
                    float ph = index_to_phase(h, SI);
                    this->Window[h] = Hann_Window(ph);
                }
                break;
            }
            case Window_Types::CURVED_HANN: {
                for (int h = 0; h < SI; ++h) {
                    float ph = index_to_phase(h, SI);
                    this->Window[h] = Curved_Hann_Window(ph, curve);
                }
                break;
            }
            case Window_Types::SIGMOID: {
                for (int h = 0; h < SI; ++h) {
                    float ph = index_to_phase(h, SI);
                    this->Window[h] = Sigmoid_Window(ph, curve);
                }
                break;
            }
            }

        }

        WindowArray() {
            clear();
        }



        float getWindowInd(int ind) {
            return this->Window[ind];
        }
        float* getWindow() {
            return &this->Window[0];
        }
        //input range r expected cap of input voltage (rescales to this)
        T applyWindow(T in, float r = 5.f) {
            int center = S / 2;
            //0v = center, 5v = S, -5v = 0
            T inasdex = (in * (center / r)) + center;
            inasdex = rack::math::clamp(inasdex, (T)0, T(S - 1));
            size_t dex = std::floor(inasdex);
            float frac = inasdex - dex;
            T curve = rack::math::crossfade(Window[dex], Window[dex + 1], frac);
            //scale back from reduced range
            curve *= r;
            return curve;
        }

        T* windowBlock(T* in) {
            applyWindowtoBlock(in, &this->Output[0], &this->Window[0], S);
            return &this->Output[0];
        }
    };

    template<typename T = float, int L = 1024>
    struct SaturateCurve {
        enum CType {
            FULL,
            EVEN_HW, //half wave rectify
            EVEN_FW, //full wave rectify
            SIN,
            NUM_CURVES
        };

        T CurveArray[L];
        //as above, this sigmoid will only really be good for negative values of x
        T sigmoid(T x) {
            return 1.f / (1.f + EulerToPower(-x));
        }
        //run once at init, provided as constructor
        void preComputeCurve(CType curve = FULL) {
            switch (curve) {
            default: {}
            case FULL: {
                for (int i = 0; i < L / 2; ++i) {
                    //create phase from -5 to +5 that will only travel from -5 to 0
                    T simInput = ((float)i / (float)L) * 10.f - 5.f;
                    //use symmetric nature to ease things
                    CurveArray[i] = sigmoid(simInput) * 2.f - 1.f;
                    CurveArray[L - i - 1] = -CurveArray[i];
                }
                break;
            }
            case EVEN_HW: {
                for (int i = 0; i < L / 2; ++i) {
                    //create phase from -5 to +5
                    T simInput = ((float)i / (float)L) * 10.f - 5.f;
                    //the half wave version of even saturatio just cuts off negative voltages. harsh
                    CurveArray[i] = 0;
                    CurveArray[L - i - 1] = -(sigmoid(simInput) * 2.f - 1.f);
                }
                break;
            }
            case EVEN_FW: {
                for (int i = 0; i < L / 2; ++i) {
                    //create phase from -5 to +5
                    T simInput = ((float)i / (float)L) * 10.f - 5.f;
                    T sigm = sigmoid(simInput) * 2.f - 1.f;
                    //full wave even is like bouncy ball
                    CurveArray[i] = -sigm;
                    CurveArray[L - i - 1] = -sigm;
                }
                break;
            }
            case SIN: {
                for (int i = 0; i < L; ++i) {
                    //create phase from -5 to +5
                    //imprinting a sinusoid gives wavefoldery behavior 
                    T simInput = ((float)i / (float)L) * 10.f - 5.f;
                    T sigmee = sigmoid(simInput) * 2.f - 1.f;
                    T sigm = rack::simd::sin(simInput / 5.f * _2_PI) / 2.f;
                    sigm -= sigmee;
                    CurveArray[i] = sigm;

                }
                break;
            }
            }
        }
        SaturateCurve() {
            preComputeCurve();
        }
        SaturateCurve(CType curve) {
            preComputeCurve(curve);
        }

        T getCurveDirect(int frame) {
            int pt = frame % L;
            return CurveArray[pt];
        }

        //maps input in range +-5v to location on curvePar that ranges +-1
        //inputs beyond +-5v are capped

        T applyCurve(T in, T tension) {
            int center = L / 2;
            //0v = center, 5v = L, -5v = 0
            T inasdex = (in * (center / 5.f)) + center;
            inasdex = rack::math::clamp(inasdex, (T)0, T(L - 1));
            size_t dex = std::floor(inasdex);
            float frac = inasdex - dex;
            T curve = rack::math::crossfade(CurveArray[dex], CurveArray[dex + 1], frac);
            curve = normalCurve(-1.f, 1.f, curve, tension);
            //scale back from curvePar to input range capped at +-5v
            curve *= 5.f;
            return curve;
        }
    };


}
}

