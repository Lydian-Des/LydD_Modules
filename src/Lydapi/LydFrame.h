#pragma once
#include <array>
#include "LydCommon.h"
namespace LydD {

    //multichannel audio frame with overloads, simd safe
    //OVERLOADS ASSUME FRAMES OF SAME 'N' (and T but thats slightly less critical)
    template<typename T = float, int N = 2>
    struct FrameStereo {
        std::array<T, N> channel;
        FrameStereo() {
            std::array<T, N> tmp;
            tmp.fill(0);
            channel = tmp;
        }
    
        FrameStereo(T lr) {
            std::array<T, N> tmp;
            tmp.fill(lr);
            channel = tmp;
        }
        FrameStereo(T l, T r){
            channel[0] = l;
            channel[1] = r;
        }
        FrameStereo(T a[N]) {
            for (int i = 0; i < N; ++i) {
                channel[i] = a[i];
            }
        }
        FrameStereo(std::array<T, N> a)  {
            channel = a;
        }
        //index access
        T& operator[](size_t i) {
            return channel[i];
        }
        const T& operator[](size_t i) const {
            return channel[i];
        }
        //set, with scalar
        FrameStereo& operator=(const FrameStereo& f) = default;
        FrameStereo& operator=(T f) {
            for (int i = 0; i < N; ++i) {
                channel[i] = f;
            }
            return *this;
        }

        //these dont check values, only if is the same instance
        friend bool operator!=(const FrameStereo& f, const FrameStereo& b) {
            return { &f != &b };
        }
        friend bool operator==(const FrameStereo& f, const FrameStereo& b) {
            return { &f == &b };
        }


        friend FrameStereo operator>(const FrameStereo& f, const FrameStereo& b)  {

            FrameStereo<T, N> tru;
            for (int i = 0; i < N; ++i) {
                tru[i] = f[i] > b[i];
            }
            return tru;
        }
        friend FrameStereo operator<(const FrameStereo& f, const FrameStereo& b)  {

            FrameStereo<T, N> tru;
            for (int i = 0; i < N; ++i) {
                tru[i] = f[i] < b[i];
            }
            return tru;
        }
        friend FrameStereo operator>=(const FrameStereo& f, const FrameStereo& b) {

            FrameStereo<T, N> tru;
            for (int i = 0; i < N; ++i) {
                tru[i] = f[i] >= b[i];
            }
            return tru;
        }
        friend FrameStereo operator<=(const FrameStereo& f, const FrameStereo& b) {

           FrameStereo<T, N> tru;
            for (int i = 0; i < N; ++i) {
                tru[i] = f[i] <= b[i];
            }
            return tru;
        }
        //other frames
        FrameStereo& operator+=(const FrameStereo& f) {
            for (int i = 0; i < N; ++i) {
                channel[i] += f.channel[i];
            }
            return *this;
        }
        FrameStereo& operator-=(const FrameStereo& f) {
            for (int i = 0; i < N; ++i) {
                channel[i] -= f.channel[i];
            }
            return *this;
        }
        FrameStereo& operator*=(const FrameStereo& f) {
            for (int i = 0; i < N; ++i) {
                channel[i] *= f.channel[i];
            }
            return *this;
        }
        FrameStereo& operator/=(const FrameStereo& f) {
            for (int i = 0; i < N; ++i) {
                channel[i] /= f.channel[i];
            }
            return *this;
        }
        //scalar values
        FrameStereo& operator+=(const T& f) {
            for (int i = 0; i < N; ++i) {
                channel[i] += f;
            }
            return *this;
        }
        FrameStereo& operator-=(const T& f) {
            for (int i = 0; i < N; ++i) {
                channel[i] -= f;
            }
            return *this;
        }
        FrameStereo& operator*=(const T& f) {
            for (int i = 0; i < N; ++i) {
                channel[i] *= f;
            }
            return *this;
        }
        FrameStereo& operator/=(const T& f) {
            for (int i = 0; i < N; ++i) {
                channel[i] /= f;
            }
            return *this;
        }

        //other frames
        friend FrameStereo operator+(FrameStereo a, const FrameStereo& f) {
            FrameStereo<T, N> pls;
            for (int i = 0; i < N; ++i) {
                pls[i] = a[i] + f[i];
            }
            return pls;
        }
        friend FrameStereo operator-(FrameStereo a, const FrameStereo& f) {
            FrameStereo<T, N> mins;
            for (int i = 0; i < N; ++i) {
                mins[i] = a[i] - f[i];
            }
            return mins;
        }
        friend FrameStereo operator*(FrameStereo a, const FrameStereo& f) {
            FrameStereo<T, N> muls;
            for (int i = 0; i < N; ++i) {
                muls[i] = a[i] * f[i];
            }
            return muls;
        }
        friend FrameStereo operator/(FrameStereo a, const FrameStereo& f) {
            FrameStereo<T, N> divs;
            for (int i = 0; i < N; ++i) {
                divs[i] = a[i] / f[i];
            }
            return divs;
        }

        //scalar values
        friend FrameStereo operator+(const T f, FrameStereo& s) {
            FrameStereo<T, N> pls;
            for (int i = 0; i < N; ++i) {
                pls[i] = s[i] + f;
            }
            return pls;
        }
        friend FrameStereo operator-(const T f, FrameStereo& s) {
            FrameStereo<T, N> mins;
            for (int i = 0; i < N; ++i) {
                mins[i] = s[i] - f;
            }
            return mins;
        }
        friend FrameStereo operator*(const T f, FrameStereo& s) {
            FrameStereo<T, N> muls;
            for (int i = 0; i < N; ++i) {
                muls[i] = s[i] * f;
            }
            return muls;
        }
        friend FrameStereo operator/(const T f, FrameStereo& s) {
            FrameStereo<T, N> divs;
            for (int i = 0; i < N; ++i) {
                divs[i] = s[i] / f;
            }
            return divs;
        }
        //polarity
        FrameStereo operator+() const {
            return *this;
        }
        FrameStereo operator-() const {
            std::array<T, N> neg;
            for (int i = 0; i < N; ++i) {
                neg[i] = -this->channel[i];
            }

            return FrameStereo(neg);
        }

        //concatenate Frame into single T (simple sum)
        explicit operator T() const noexcept {
            T f = T(0);
            for (int i = 0; i < N; ++i) {
                f += this->channel[i];
            }
            return f;
        }


        //WARNING:::: L and R must be half size of THIS(THIS must be even)
        void interleave_LR(const FrameStereo<T, N / 2>& L, const FrameStereo<T, N / 2>& R) {
            for (int i = 0; i < N; i += 2) {
                this->channel[i] = L.channel[i / 2];
                this->channel[i + 1] = R.channel[i / 2];
            }
        }


    };
    using rack::simd::ifelse;
    template<typename T = float, int N = 2>
    FrameStereo<T, N> ifelse(FrameStereo<T, N> comp, FrameStereo<T, N> a , FrameStereo<T, N> b) {
        FrameStereo<T, N> res;
        for (int i = 0; i < N; ++i) {
            res[i] = comp[i] == T(1) ? a[i] : b[i];
        }
        return res;
    }
    using std::abs;
    template<typename T = float, int N = 2>
    FrameStereo<T, N> abs(FrameStereo<T, N> f) {
        FrameStereo<T, N> pos;
        for (int i = 0; i < N; ++i) {
            pos[i] = abs(f[i]);
        }
        return pos;
    }
    using std::pow;
    template<typename T = float, int N = 2>
    FrameStereo<T, N> pow(FrameStereo<T, N> f, FrameStereo<T, N> exp) {
        FrameStereo<T, N> po;
        for (int i = 0; i < N; ++i) {
            po[i] = pow(f[i], exp[i]);
        }
        return po;
    }
    template<typename T = float, int N = 2>
    FrameStereo<T, N> pow(FrameStereo<T, N> f, T exp) {
        FrameStereo<T, N> po;
        for (int i = 0; i < N; ++i) {
            po[i] = pow(f[i], exp);
        }
        return po;
    }
    using std::exp;
    template<typename T = float, int N = 2>
    FrameStereo<T, N> exp(FrameStereo<T, N> f) {
        FrameStereo<T, N> ex;
        for (int i = 0; i < N; ++i) {
            ex[i] = exp(f[i]);
        }
        return ex;
    }
    using std::sqrt;
    template<typename T = float, int N = 2>
    FrameStereo<T, N> sqrt(FrameStereo<T, N> f) {
        FrameStereo<T, N> sq;
        for (int i = 0; i < N; ++i) {
            sq[i] = sqrt(f[i]);
        }
        return sq;
    }
    using LydD::clamp;
    template<typename T = float, int N = 2>
    FrameStereo<T, N> clamp(FrameStereo<T, N> x, FrameStereo<T, N> a = FrameStereo < T, N>(0.f), FrameStereo<T, N> b = FrameStereo < T, N>(1.f)) {
        FrameStereo<T, N> cl;
        for (int i = 0; i < N; ++i) {
            cl[i] = fmin(fmax(x[i], a[i]), b[i]);
        }
        return cl;
    }
    template<typename T = float, int N = 2>
    FrameStereo<T, N> clamp(FrameStereo<T, N> x, T a = T(0), T b = T(1)) {
        FrameStereo<T, N> cl;
        for (int i = 0; i < N; ++i) {
            cl[i] = fmin(fmax(x[i], a), b);
        }
        return cl;
    }
    template<typename T = float, int N = 2>
    FrameStereo<T, N> smooth_clamp(FrameStereo<T, N> x, T a = T(0), T b = T(1), T k = T(0.2)) {
        FrameStereo<T, N> cl;
        for (int i = 0; i < N; ++i) {
            cl[i] = smooth_min(smooth_max(x[i], a, k), b, k);
        }
        return cl;
    }

   
}


