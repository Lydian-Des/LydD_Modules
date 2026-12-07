#pragma once
#include <atomic>
#include <complex>
#include <cmath>
#include "LydBuffers.h"

/// <summary>
/// currently a dumping ground for unused ideas i dont wanna get rid of fully yet
/// </summary>

namespace LydD {
namespace Filter {


	template <typename T = float>
	struct kelbaumScatter {
		T inP1;
		T inP2;
		T outP1;
		T outP2;
		T Ki;
		rack::dsp::TRCFilter<T> _DCremove[2];
		enum Endedness {
			OPEN_ENDED,
			BACK_CAPPED,
			FRONT_CAPPED,
			NUM_ENDS
		};
		Endedness State;
		void clear() {
			inP1 = 0;
			inP2 = 0;
			outP1 = 0;
			outP2 = 0;
			Ki = 0;
			for (int d = 0; d < 2; ++d) {
				_DCremove[d].reset();
			}
		}

		kelbaumScatter() {
			for (int d = 0; d < 2; ++d) {
				_DCremove[d].setCutoffFreq(0.002267f);
			}
			this->clear();
		}
		kelbaumScatter(Endedness s) {
			for (int d = 0; d < 2; ++d) {
				_DCremove[d].setCutoffFreq(0.002267f);
			}
			this->clear();
			this->State = s;
		}
		void setState(Endedness s) {
			this->State = s;
		}
		void setCoeff(T zF, T zB, T dec) {
			this->Ki = ((zF - zB) / (zF + zB)) * dec * 0.65f;
		}
		void pushRailsOpen(T inF, T inB) {
			this->inP1 = inF;
			this->inP2 = inB;
		}
		void pushBackCap(T inF) {
			this->inP1 = inF;
			this->inP2 = 0;
		}
		void pushFrontCap(T inB) {
			this->inP1 = 0;
			this->inP2 = inB;
		}
		void scatterOpen() {
			T combine = (inP1 - inP2) * Ki;

			T p1 = ((this->inP1 + combine));
			T p2 = ((this->inP2 + combine));
			p1 = lazyAlias(p1, this->outP1);
			_DCremove[0].process(p1);
			p1 = _DCremove[0].highpass();
			p2 = lazyAlias(p2, this->outP2);
			_DCremove[1].process(p2);
			p2 = _DCremove[1].highpass();
			this->outP1 = p1;
			this->outP2 = p2;
		}
		//caps always mix in a shrunk inverted way to help with overload
		void scatterBackCap() {
			T reflect = -this->inP1 * Ki;
			T pf = this->inP1 + reflect;
			pf = lazyAlias(pf, this->outP2);
			_DCremove[0].process(pf);
			pf = _DCremove[0].highpass();
			this->outP2 = pf;
		}
		void scatterFrontCap() {
			T reflect = this->inP2 * Ki;
			T pb = -this->inP2 + reflect;
			pb = lazyAlias(pb, this->outP1);
			_DCremove[1].process(pb);
			pb = _DCremove[1].highpass();
			this->outP1 = pb;
		}
		void scatterU() {
			this->outP1 = this->inP1;
			this->outP2 = this->inP2;
		}
		void pullRailsOpen(T* F, T* B) {
			*F = this->outP1;
			*B = this->outP2;
		}
		void pullBackCap(T* F) {
			*F = this->outP2;
		}
		void pullFrontCap(T* B) {
			*B = this->outP1;
		}
		//front side and back side(just send 0 to whatever is capped), and returns for same
		void process(T inF, T inB, T* F = nullptr, T* B = nullptr) {
			switch (State) {
			default: {}
			case OPEN_ENDED: {
				pushRailsOpen(inF, inB);
				scatterOpen();
				pullRailsOpen(F, B);
				break;
			}
			case BACK_CAPPED: {
				pushBackCap(inF);
				scatterBackCap();
				pullBackCap(F);
				break;
			}
			case FRONT_CAPPED: {
				pushFrontCap(inB);
				scatterFrontCap();
				pullFrontCap(B);
				break;
			}
			}
		}
	};





	//template<typename T = float>
	struct Static_Elliptic_Filter {
		float a[2]{ 0.5800426201020779, -0.3004710635260771 };
		float b[3]{ 0.3766401502199788, 0.33649323781941365, 0.37664015021997893 };
		float c[2]{ 0.501163681413877, -0.5823299106704128 };
		float d[3]{ 0.25, -0.3385313853149811, 0.25 };
		rack::dsp::BiquadFilter stage_1;
		rack::dsp::BiquadFilter stage_2;
		float aa[2];
		float bb[3];
		float cc[2];
		float dd[3];

		void reset() {
			stage_1.reset();
			stage_2.reset();
		}

		//wrongass global altering , no good maths (v 0->1)
		void alter_coeffs(float v) {
			float a0m = v * -2.30623;
			float a1m = v * 0.17372;
			float b0m = v * 0.7929;
			float b1m = v * 2.01071;
			float b2m = v * 0.7929;
			float c0m = v * -3.05657;
			float c1m = v * 1.0066101;
			float d0m = v < 0.01f ? 0.f : 0.25f;
			float d1m = v * 1.2313;
			float d2m = v < 0.01f ? 0.f : 0.25f;
			aa[0] = a[0] + a0m;
			aa[1] = a[1] + a1m;

			bb[0] = b[0] + b0m;
			bb[1] = b[1] + b1m;
			bb[2] = b[2] + b2m;

			cc[0] = c[0] + c0m;
			cc[1] = c[1] + c1m;

			dd[0] = d[0] + d0m;
			dd[1] = d[1] + d1m;
			dd[2] = d[2] + d2m;
			stage_1.setCoefficients(bb, aa);
			stage_2.setCoefficients(dd, cc);
		}

		Static_Elliptic_Filter() {
			for (int i = 0; i < 3; ++i) {
				bb[i] = b[i];
				dd[i] = d[i];
			}
			for (int i = 0; i < 2; ++i) {
				aa[i] = a[i];
				cc[i] = c[i];
			}
			stage_1.setCoefficients(bb, aa);
			stage_2.setCoefficients(dd, cc);
		}
		float process(float in) {
			float st1 = stage_1.process(in);
			float st2 = stage_2.process(st1);
			return st2;
		}

	};


}
}