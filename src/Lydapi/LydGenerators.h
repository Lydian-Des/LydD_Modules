#pragma once
#include <math.h>
#include <cmath>


namespace LydD {
namespace Generator {
	//base of 1hz for 0volts

	template<typename T = float>
	struct Base_Gen_Data {
		T sin_out;
		T cos_out;
		T saw_out;
		T ramp_out;
		T square_out;
		T tri_out;
		T freq;
		T phase;
		T pwm;
		T freq_0v;
		float s_r;
		virtual void pass_time();
		virtual void process();

		void set_new_base_freq(T f) {
			this->freq_0v = f;
		}
		void set_sampleRate(float s) {
			this->s_r = s;
		}
		void Set_Freq(T voct) {
			this->freq = VoltToFreq(voct, T(0), this->freq_0v);
		}

		//pw = -1 -> 1 :: 0 == 50%
		void Set_PWM(T pw) {
			T pwc = rack::simd::clamp(pw, T(-0.999), T(0.999));
			this->pwm = pwc;
		}
	};

	template<typename T = float>
	struct simple_LFO : Base_Gen_Data<T>{
		T norm_phase;
		bool lazysin = true;
		simple_LFO() {
			this->freq_0v = 1.f;
		}
		void sin_accuracy(bool lazy = true) {
			lazysin = lazy;
		}

		void pass_time() override {
			incrementPhase(this->freq, this->s_r, &this->phase);
			norm_phase = this->phase * T(_2PIto1);
		}
		void process_rampsaw() {
			this->ramp_out = norm_phase;
			this->ramp_out *= 2.f;
			this->ramp_out -= 1.f;
			this->saw_out = normalCurve(T(-1), T(1), -this->ramp_out, this->pwm);
			this->ramp_out = normalCurve(T(-1), T(1), this->ramp_out, this->pwm);

		}
		void process_sincos() {
			if (lazysin) {
				this->sin_out = sinApproxNick(this->phase);
				this->cos_out = cosApproxNick(this->phase);
			}
			else {
				this->sin_out = rack::simd::sin(this->phase);
				this->cos_out = rack::simd::cos(this->phase);
			}
			this->sin_out = normalCurve(T(-1), T(1), this->sin_out, this->pwm);
			this->cos_out = normalCurve(T(-1), T(1), this->cos_out, this->pwm);
		}
		void process_squtri() {
			T puws = this->pwm * 0.5f + 0.5f;
			this->square_out = rack::simd::ifelse((norm_phase < puws), T(1), T(-1));
			T tribase = rack::simd::ifelse((norm_phase < T(0.5)), norm_phase, 1.f - norm_phase);
			tribase = tribase * 4.f - 1.f;
			this->tri_out = normalCurve(T(0), T(1), tribase, this->pwm);
		}
		void process() override {
			pass_time();
			process_sincos();
			process_rampsaw();
			process_squtri();
		}

		T Get_Sin() {
			return this->sin_out;
		}
		T Get_Cos() {
			return this->cos_out;
		}
		T Get_Saw() {
			return this->saw_out;
		}
		T Get_Ramp() {
			return this->ramp_out;
		}
		T Get_Square() {
			return this->square_out;
		}
	};



}
}