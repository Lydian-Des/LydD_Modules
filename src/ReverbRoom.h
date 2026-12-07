#pragma once
#include "Lydapi/LydBase.h"


using namespace LydD;
using namespace LydD::Filter;
using namespace LydD::Delay;

// when run on 4 channels, this mimicks the mixing portion of an erbe verb diagram
//size must be even, lanes and output must be of length size
//lanes is pointer to input array of channels sample
//out is pointer to array of mixed channels return
//ret is pointer to single value summed return
template <typename T = float>
void ShuffleMix(T* lanes, T FB, int size, T* out = nullptr, T* ret = nullptr) {
	//rescale decay/feedback, 0-0.3 doesnt let enough thru, 0ver 0.5 is too much
	T dec = lerp(0.35f, 0.48f, 0.f, 1.f, FB);
	//take Pairs and mix them
	T Ps[size];
	for (int i = 0; i < size; i += 2) {
		Ps[i] = lanes[i] - lanes[i + 1];
		Ps[i + 1] = lanes[i] + lanes[i + 1];
	}
	//take opposing pairs from resulting mix
	T Sms[size];
	T mix = 0;
	int hs = size / 2;
	for (int j = 0; j < hs; ++j) {
		Sms[j] = (Ps[j] - Ps[j + hs]) * dec * 0.95;
		Sms[j + hs] = (Ps[j] + Ps[j + hs]) * dec * 0.95;
		mix += (Sms[j] + Sms[j + hs]) * 0.5;
	}

	
	if (out) {
		std::memcpy(out, &Sms, sizeof(T) * size);
	}
	if (ret) {
		*ret = mix;
	}
}

/*schema
*  - & + here mean addition or subtraction of groups, not necessarily negative result
	for example of 6 channels: (odd halfsize)

	0			1			2			3			4			5		
	|			|			|			|			|			|		
	01-			01+			23-			23+			45-			45+		
	|			|			|			|			|			|		
	(01-23+)-   (01+45-)-	(23-45+)-	(01-23+)+   (01+45-)+	(23-45+)+

	for 8 channels: (even halfsize)

	0			1			2			3			4			5			6			7
	|			|			|			|			|			|			|			|
	01-			01+			23-			23+			45-			45+			67-			67+
	|			|			|			|			|			|			|			|
	(01-45-)-   (01+45+)-	(23-67-)-	(23+67+)-   (01-45-)+	(01+45+)+	(23-67-)+	(23+67+)+	
*/
//assignment can be same object as 'in'
template <typename T = float, int N = 4>
FrameStereo<T, N> ShuffleMix(FrameStereo<T, N> in, T gain = 0.5f, T* sum = nullptr) {
	int hs = N / 2;
	T mix = 0;
	FrameStereo<T, N> _p;
	//mix nearest pairs by + & -
	for (int i = 0; i < N; i += 2) {
		_p[i] = in[i] - in[i + 1];
		_p[i + 1] = in[i] + in[i + 1];
	}
	//mix resulting opposing pairs + & -
	FrameStereo<T, N> _s;
	for (int j = 0; j < hs; ++j) {
		_s[j] = (_p[j] - _p[j + hs]) * gain * 0.95;
		_s[j + hs] = (_p[j] + _p[j + hs]) * gain * 0.95;
		mix += (_s[j] + _s[j + hs]) * 0.5;
	}
	if (sum) *sum = mix;
	return _s;
}



float Hada8[8][8] = {  {1,  1, 1,  1, 1,  1, 1,  1},
	                   {1, -1, 1, -1, 1, -1, 1, -1},
	                   {1, 1, -1, -1, 1, 1, -1, -1},
					   {1, -1, -1, 1, 1, -1, -1, 1},
					   {1, 1, 1, 1, -1, -1, -1, -1},
					   {1, -1, 1, -1, -1, 1, -1, 1},
					   {1, 1, -1, -1, -1, -1, 1, 1},
					   {1, -1, -1, 1, -1, 1, 1, -1} };

static const float Hada4[4][4] = { {1, 1,  1,  1},
								{1, -1, 1, -1},
								{1, 1, -1, -1},
								{1, -1, -1, 1} };
template <typename T = float, typename P = T>
FrameStereo<T,4> Hadamard4_Coeff(FrameStereo<T, 4> chans, P gain)
{

	FrameStereo<T, 4> rslt(T(0));
	for (int r = 0; r < 4; r++) {
		for (int c = 0; c < 4; c++) {
			rslt[r] += chans[c] * (Hada4[r][c] * gain);
		}
	}
	return rslt;
}

static const float Ortho4[4][4] = {    {1, 0, 0, 0},
									   {0, -1, 0, 0},
									   {0, 1, -1, 0},
									   {1, 0, 0, 1} };
//gain shouldnt go over 1, cohese expects 0 - 1
template <typename T = float, typename P = T>
FrameStereo<T, 4> Hada_Cohesion_Mixer4(FrameStereo<T, 4> chans, P gain ,P cohese) {
	FrameStereo<T, 4> rslt(T(0));
	for (int r = 0; r < 4; r++) {
		for (int c = 0; c < 4; c++) {
			float matmix = base_crossfade(Hada4[r][c], Ortho4[r][c], 0.f);
			rslt[r] += chans[c] * (matmix * gain);
		}
	}
	return rslt;
}


//P not safe as float_4 or other complex types T might be
static const int KN = 10;
template <typename T = float, size_t S = 44100, typename P = T>
struct Kaballah_SDN {
	static const int max_ap_size = 4096;
	static const int two_sec = 131072; //nearest power of 2 > 2 seconds (@44.1khz)
	const P max_samps = static_cast<T>(S);
	const P min_samps = 24;// min samples for delay time, max is S
	LydD::Generator::simple_LFO<P> _mod;
	N_Channel_Lerp_DelayLine<T, S * 2, 2> _mouth;//stereo
	N_Channel_Lerp_DelayLine<T, S, 4> _sephi_short;
	N_Channel_Lerp_DelayLine<T, S, 4> _sephi_long;
	N_Channel_AllPass<T, max_ap_size, 4> _uncolor;
	N_Channel_Lerp_DelayLine<T, two_sec, 4> _predelay;
	Simple_BP<FrameStereo<T, 4>, float> _damp_band;
	AllPass2nd<FrameStereo<T, 4>, P> _ap_band[2];
	FrameStereo<T, 4> mouth_out;
	FrameStereo<T, 4> mouth_early;
	FrameStereo<T, 4> short_pull;
	FrameStereo<T, 4> long_pull;
	FrameStereo<T, 4> ap_pull;
	FrameStereo<T, 4> damp_pull;
	FrameStereo<T, 4> final_feed;
	FrameStereo<T, 8> ears_out; 
	std::array<P, 4> ap_lng_b{ 53, 139, 87, 197 };
	std::array<P, 4> ap_lng;
	std::array<P, 4> short_dists_b{217, 169, 353, 81};// {243, 111, 159, 317};
	std::array<P, 4> short_dists;
	std::array<P, 4> long_dists_b{ 973, 1269, 597, 1647 };
	std::array<P, 4> long_dists;
	std::array<P, 8> mouth_dists_b{113, 170, 179, 193, 163, 257, 285, 401};//{ 113, 179, 247, 396,  523, 751, 1013, 1381};
	std::array<P, 8> mouth_dists_P;
	std::array<P, 8> mouth_dists;
	std::array<P, 8> ear_dists_b{407, 281, 255, 167, 189, 178, 171, 111};// { 881, 673, 491, 423, 356, 231, 242, 220 };
	std::array<P, 8> ear_dists;

	std::array<P, 8> m_ang_mult_L;
	std::array<P, 8> m_ang_mult_R;
	std::array<P, 8> e_ang_mult_L;
	std::array<P, 8> e_ang_mult_R;
	//which node						  0     1      3        5       7      6        4    2
	//radians		                	270`, 330`,    30`,    60`,    90`,   120`,   180`, 240` 
	std::array<P, 8> mouth_circle_b{ 4.7124, 5.7596, 0.5236, 1.0472, 1.5708, 2.0944, 3.1415, 4.1888 };
	std::array<P, 8> ear_circle_b{ 4.7124, 5.7596, 0.5236, 1.0472, 1.5708, 2.0944, 3.1415, 4.1888 };


	P Decay;
	P reflection;
	P scale = 1.69;
	P slap_time = 0;
	P echo_mix = 0;
	P mod_gain = 0;
	P mod_curve = 0;
	P modL;
	P modR;
	FrameStereo<T, 4> pre_delay;

	void clear() {
		_sephi_short.clear();
		_sephi_long.clear();
		_mouth.clear();
		_predelay.clear();
		_damp_band.clear();
		_ap_band[0].reset();
		_ap_band[1].reset();
	}
	Kaballah_SDN() {
		clear();
		short_dists = short_dists_b;
		long_dists = long_dists_b;
		mouth_dists = mouth_dists_b;
		ear_dists = ear_dists_b;
		ap_lng = ap_lng_b;
		_damp_band.Set_Params(2000.f, 5000.f, 44100.f);
		_ap_band[0].setCoeffs(P(1000), P(5000), 44100.f);
		_ap_band[1].copyCoeffs(&_ap_band[0]);
		_mod.set_sampleRate(44100.f);
		_mod.set_new_base_freq(0.2f);
		_mod.Set_Freq(0.f);
		_mod.sin_accuracy(false);
		Decay = 0.5f;
		reflection = 0.6f;
		_sephi_short.Set_Delays(&short_dists[0]);
		_sephi_long.Set_Delays(&long_dists[0]);
		_uncolor.Set_Delays(&ap_lng[0]);
		_uncolor.Set_Feed_Gain(0.3);
		for (int i = 0; i < 8; ++i) {
			P cosmak = cosApproxNick(mouth_circle_b[i]);
			cosmak = cosmak * 0.5 + 0.5; // all pos cos
			P negcos = 1.f - cosmak; //180` out of phase
			m_ang_mult_L[i] = cosmak;
			m_ang_mult_R[i] = negcos;
			e_ang_mult_L[i] = cosmak;
			e_ang_mult_R[i] = negcos;
		}
	}

	//taken care of internally via 'drop' in Set_Size, probs dont call this
//size 0-1 scales to ~2 seconds at 1.f
	void drop_mouth(P size = 0) {
		P ts = size * two_sec;

		for (int i = 0; i < 8; ++i) {
			mouth_dists[i] = rack::math::clamp(mouth_dists_P[i] + ts, min_samps, max_samps * 2 - 1);
		}
	}


	//scales up maximum room size. maximum S of course
	void set_time_scale(float new_max_time) {
		float nmt = (new_max_time < float(S)) ? new_max_time : float(S) - 1;
		float newscale = nmt / 4096.f; //give a lil headroom from actual largest base time
		scale = newscale;
	}

	//send cut and band in Hz, max 10000
	void Set_Band_Damp(P center_cut, P band, float sr) {
		P cut = clamp(center_cut, P(40), P(10000));
		P bnd = clamp(band, P(100), P(10000));
		_damp_band.Set_Params(cut, P(5000), sr);
		_ap_band[0].setCoeffs(cut, bnd, sr);
		_ap_band[1].copyCoeffs(&_ap_band[0]);

	}
	//d 0-1, scales internally
	void Set_Decay(P d) {
		P dd = normalCurve(0.f, 1.f, d, -0.89f);
		P toler = 0.528f - ((1.f / scale) * 0.002f);
		Decay = lerp(P(0.34), toler, P(0), P(1), dd) ;
	}

	//time and gain 0-1 (time scales to 2 seconds at 1.f)
	//low times should have low gain
	void Drop_Floor(P time, P gain) {
		P t = time * two_sec;
		P ts4[4] = { t, t + 11, t + 41, t - 37 };
		_predelay.Set_Delays(ts4);

		echo_mix = gain * 0.86f;
	}
	//f in Hz, g 0-1 gain, c -1 - 1 curve(makes a 'hump' or inverse in the sine wave)
	void Set_Mod_Pars(P f, P g, P c) {
		_mod.Set_Freq(f);
		mod_gain = g;
		mod_curve = c;
	}


	void Set_Size(P sizeL, P sizeR, P drop = 0) {
		P tl = sizeL * scale;
		P tr = sizeR * scale;
		_mod.pass_time();
		_mod.process_sincos();
		modL = normalCurve(P(-1), P(1), _mod.Get_Sin(), mod_curve) * mod_gain * 100.f;
		modR = normalCurve(P(-1), P(1), _mod.Get_Cos(), mod_curve) * mod_gain * 100.f;
		for (int i = 0; i < 4; i += 2) {
			short_dists[i] = (short_dists_b[i] * tl) + short_dists_b[i];
			short_dists[i + 1] = (short_dists_b[i + 1] * tr) + short_dists_b[i + 1];
			long_dists[i] = (long_dists_b[i] * tr) + long_dists_b[i] + modL;
			long_dists[i + 1] = (long_dists_b[i + 1] * tl) + long_dists_b[i + 1] + modR;
			ap_lng[i] = (ap_lng_b[i] * (sizeL * 3.75f)) + ap_lng_b[i];
			ap_lng[i + 1] = (ap_lng_b[i + 1] * (sizeR * 3.75f)) + ap_lng_b[i + 1];
		}

		for (int i = 0; i < 8; i += 2) {
			mouth_dists_P[i] = (mouth_dists_b[i] * (tr)) + mouth_dists_b[i];
			mouth_dists_P[i + 1] = (mouth_dists_b[i + 1] * (tl)) + mouth_dists_b[i + 1];
		}
		//mouth_dists = mouth_dists_P;
		drop_mouth(drop);

		_sephi_short.Set_Delays(&short_dists[0]);
		_sephi_long.Set_Delays(&long_dists[0]);
		_uncolor.Set_Delays(&ap_lng[0]);
	}

	//rad = angle in radians for direct path gain
	void Rotate_Mouth(P rads) {
		rack::simd::float_4 cosins[2];
		rack::simd::float_4 pos[2];
		rack::simd::float_4 neg[2];
		for (int i = 0; i < 2; ++i) {
			int j = i * 4;
			rack::simd::float_4 coss{ mouth_circle_b[j], mouth_circle_b[j + 1],
									 mouth_circle_b[j + 2], mouth_circle_b[j + 3] };
			cosins[i] = rack::simd::cos(coss + rads);
			pos[i] = rack::simd::clamp(cosins[i], P(0), P(1)); // all pos cos
			neg[i] = rack::simd::clamp(-cosins[i], P(0), P(1)); // all pos cos
		}
		for (int i = 0; i < 8; ++i) {
			int j = i / 4;
			int k = i % 4;
			m_ang_mult_L[i] = pos[j][k];
			m_ang_mult_R[i] = neg[j][k];
		}
	}
	//angle of ears listening to walls
	void Rotate_Ears(P rads) {
		rack::simd::float_4 cosins[2];
		rack::simd::float_4 pos[2];
		rack::simd::float_4 neg[2];
		for (int i = 0; i < 2; ++i) {
			int j = i * 4;
			rack::simd::float_4 coss{ ear_circle_b[j], ear_circle_b[j + 1],
									 ear_circle_b[j + 2], ear_circle_b[j + 3] };
			cosins[i] = rack::simd::cos(coss + rads);
			pos[i] = rack::simd::clamp(cosins[i], P(0), P(1)); // all pos cos
			neg[i] = rack::simd::clamp(-cosins[i], P(0), P(1)); // all pos cos
		}
		for (int i = 0; i < 8; ++i) {
			int j = i / 4;
			int k = i % 4;
			e_ang_mult_L[i] = pos[j][k];
			e_ang_mult_R[i] = neg[j][k];
		}

	}


	void Speak(FrameStereo<T, 2> in) {
		_mouth.Push(in);
		FrameStereo<T, 2> m0 =_mouth.Pull_Taps_Indexed(mouth_dists[0]);
		m0[0] *= m_ang_mult_L[0];
		m0[1] *= m_ang_mult_R[0];
		mouth_out[0] = T(m0);
		FrameStereo<T, 2> m1 = _mouth.Pull_Taps_Indexed(mouth_dists[1]);
		m1[0] *= m_ang_mult_L[1];
		m1[1] *= m_ang_mult_R[1];
		mouth_out[1] = T(m1);
		FrameStereo<T, 2> m2 = _mouth.Pull_Taps_Indexed(mouth_dists[2]);
		m2[0] *= m_ang_mult_L[7];
		m2[1] *= m_ang_mult_R[7];
		mouth_out[2] = T(m2);
		FrameStereo<T, 2> m3 = _mouth.Pull_Taps_Indexed(mouth_dists[3]);
		m3[0] *= m_ang_mult_L[2];
		m3[1] *= m_ang_mult_R[2];
		mouth_out[3] = T(m3);

		FrameStereo<T, 2> e0 = _mouth.Pull_Taps_Indexed(mouth_dists[4]);
		e0[0] *= m_ang_mult_L[6];
		e0[1] *= m_ang_mult_R[6];
		mouth_early[0] = T(e0);
		FrameStereo<T, 2> e1 = _mouth.Pull_Taps_Indexed(mouth_dists[5]);
		e1[0] *= m_ang_mult_L[3];
		e1[1] *= m_ang_mult_R[3];
		mouth_early[1] = T(e1);
		FrameStereo<T, 2> e2 = _mouth.Pull_Taps_Indexed(mouth_dists[6]);
		e2[0] *= m_ang_mult_L[5];
		e2[1] *= m_ang_mult_R[5];
		mouth_early[2] = T(e2); 
		FrameStereo<T, 2> e3 = _mouth.Pull_Taps_Indexed(mouth_dists[7]);
		e3[0] *= m_ang_mult_L[4];
		e3[1] *= m_ang_mult_R[4];
		mouth_early[3] = T(e3);

	}
	void process() {



		//allpass first so the input that reaches ears first is still diffuse
		_uncolor.Push(mouth_out );
		_uncolor.process();
		_uncolor.Pull_Taps(&ap_pull);
		ap_pull = ShuffleMix(ap_pull, ( 0.5f));

		_predelay.Push(-mouth_out);
		_predelay.process();
		_predelay.Pull_Taps(&pre_delay);
		pre_delay *= echo_mix;


		_sephi_short.Push( ap_pull - pre_delay - final_feed);
		_sephi_short.process();
		_sephi_short.Pull_Taps(&short_pull);
		short_pull = ShuffleMix(short_pull, (0.5f));

		short_pull = _ap_band[0].process(short_pull);
		short_pull = _ap_band[1].process(short_pull);
		
		_sephi_long.Push(-short_pull - (mouth_early * 0.8f));
		_sephi_long.process();
		_sephi_long.Pull_Taps(&long_pull);
		long_pull = Hadamard4_Coeff(long_pull, Decay);

		final_feed = _damp_band.process(-long_pull);
		final_feed = smooth_clamp(final_feed, -10.f, 10.f, 2.f);
	}
	FrameStereo<T, 2> Listen() {
		//pull one node location into stereo, mult by amount L & R should recieve
		FrameStereo<T, 2> e0 = FrameStereo<T, 2>(_sephi_short.Pull_Tap_Index(ear_dists[0], 0));
		e0[0] *= e_ang_mult_L[0];
		e0[1] *= e_ang_mult_R[0];
		ears_out[0] = T(e0);
		FrameStereo<T, 2> e1 = FrameStereo<T, 2>(_sephi_short.Pull_Tap_Index(ear_dists[1], 1));
		e1[0] *= e_ang_mult_L[1];
		e1[1] *= e_ang_mult_R[1];
		ears_out[1] = T(e1);
		FrameStereo<T, 2> e2 = FrameStereo<T, 2>(_sephi_short.Pull_Tap_Index(ear_dists[2], 2));
		e2[0] *= e_ang_mult_L[7];
		e2[1] *= e_ang_mult_R[7];
		ears_out[2] = T(e2);
		FrameStereo<T, 2> e3 = FrameStereo<T, 2>(_sephi_short.Pull_Tap_Index(ear_dists[3], 3));
		e3[0] *= e_ang_mult_L[2];
		e3[1] *= e_ang_mult_R[2];
		ears_out[3] = T(e3);
		FrameStereo<T, 2> e4 = FrameStereo<T, 2>(_sephi_long.Pull_Tap_Index(ear_dists[4], 0));
		e4[0] *= e_ang_mult_L[6];
		e4[1] *= e_ang_mult_R[6];
		ears_out[4] = T(e4);
		FrameStereo<T, 2> e5 = FrameStereo<T, 2>(_sephi_long.Pull_Tap_Index(ear_dists[5], 1));
		e5[0] *= e_ang_mult_L[3];
		e5[1] *= e_ang_mult_R[3];
		ears_out[5] = T(e5);
		FrameStereo<T, 2> e6 = FrameStereo<T, 2>(_sephi_long.Pull_Tap_Index(ear_dists[6], 2));
		e6[0] *= e_ang_mult_L[5];
		e6[1] *= e_ang_mult_R[5];
		ears_out[6] = T(e6);
		FrameStereo<T, 2> e7 = FrameStereo<T, 2>(_sephi_long.Pull_Tap_Index(ear_dists[7], 3));
		e7[0] *= e_ang_mult_L[4];
		e7[1] *= e_ang_mult_R[4];
		ears_out[7] = T(e7);

		T left_sum = ears_out[0] + ears_out[2] + ears_out[4] + ears_out[6] - ap_pull[0];
		left_sum *= 0.25f;
		T right_sum = ears_out[1] + ears_out[3] + ears_out[5] + ears_out[7] -  ap_pull[1];
		right_sum *= 0.25f;
		return FrameStereo<T, 2>(left_sum, right_sum) ;
	}


	FrameStereo<T, 2> Pull_Direct_Path() {

		T ldir = _mouth.Pull_Tap_Index(mouth_dists[3], 0) + _mouth.Pull_Tap_Index(mouth_dists[7], 0);
		T rdir = _mouth.Pull_Tap_Index(mouth_dists[2], 1) + _mouth.Pull_Tap_Index(mouth_dists[6], 1);

		return FrameStereo<T, 2>(ldir, rdir);
	}

	FrameStereo<T, 2> Get_Early() {
		return FrameStereo<T, 2>((ap_pull[0] + ap_pull[1]) * 0.5f, (ap_pull[2] + ap_pull[3]) * 0.5f);
	}
};




//S no less than 4096, must be power of 2
template <typename T = float, size_t S = 4096>
struct Stereo_Diffuser {
	const T max_samps = static_cast<T>(S);
	const T min_samps = 64;// min samples for delay time, max is S
	const float max_gain = 0.7f;
	const float min_gain = 0.3f;
	N_Tap_AllPass<T, S, 4> _diffuse[4];
	T diffuse_sum;
	T feed_gain;
	const float scale = 3.69f;
	LydD::Generator::simple_LFO<T> mods[4];
	T lfo_volts[4]{ 2.23, 1.41, 1.17, 2.62 };
	//default sizes for all taps
	//Left
	std::array<T, 4> ap_L1_base{ 187.f, 1913.f, 371.f, 1066.f };
	std::array<T, 4> ap_L2_base{ 974.f, 266.f, 690.f, 1453.f };
	//Right
	std::array<T, 4> ap_R1_base{ 523.f, 1843.f, 271.f, 1366.f };
	std::array<T, 4> ap_R2_base{ 363.f, 872.f, 171.f, 1566.f };
	
	//realtime delay values, init to same as _base
	//Left
	std::array<T, 4> ap_L1;
	std::array<T, 4> ap_L2;
	//Right
	std::array<T, 4> ap_R1;
	std::array<T, 4> ap_R2;

	FrameStereo<T, 2> stereo_out;
	void clear() {
		for (int i = 0; i < 4; ++i) {
			_diffuse[i].clear();
		}
		diffuse_sum = T(0);
		stereo_out = FrameStereo<T, 2>(T(0));
	}

	Stereo_Diffuser() {
		clear();
		for (int i = 0; i < 4; ++i) {
			mods[i].Set_Freq(lfo_volts[i], 44100.f);
		}
		ap_L1 = ap_L1_base;
		ap_L2 = ap_L2_base;
		ap_R1 = ap_R1_base;
		ap_R2 = ap_R2_base;
		_diffuse[0].Set_Delays(&ap_L1[0]);
		_diffuse[1].Set_Delays(&ap_L2[0]);
		_diffuse[2].Set_Delays(&ap_R1[0]);
		_diffuse[3].Set_Delays(&ap_R2[0]);
	}

	//global size from 0.f-1.f
	void Set_Delays(T s) {
		T fct = s * scale;
		for (int i = 0; i < 4; ++i) {
			mods[i].process();
			T msl = mods[i].Get_Sin() * 0.01f;
			T msr = mods[i].Get_Cos() * 0.01f;
			ap_L1[i] = rack::math::clamp(ap_L1_base[i] * (fct+msl), min_samps, max_samps);
			ap_L2[i] = rack::math::clamp(ap_L2_base[i] * (fct+msr), min_samps, max_samps);
			ap_R1[i] = rack::math::clamp(ap_R1_base[i] * (fct+msr), min_samps, max_samps);
			ap_R2[i] = rack::math::clamp(ap_R2_base[i] * (fct+msl), min_samps, max_samps);
		}
		_diffuse[0].Set_Delays(&ap_L1[0]);
		_diffuse[1].Set_Delays(&ap_L2[0]);
		_diffuse[2].Set_Delays(&ap_R1[0]);
		_diffuse[3].Set_Delays(&ap_R2[0]);

	}

	void Set_Delays_Stereo(T dl, T dr) {
		T fl = lerp(0.1f, 1.f, 0.f, 1.f, dl) * scale;
		T fr = lerp(0.1f, 1.f, 0.f, 1.f, dr) * scale;
		for (int i = 0; i < 4; ++i) {
			mods[i].process();
			T msl = mods[i].Get_Sin() * 0.01f;
			T msr = mods[i].Get_Cos() * 0.01f;
			ap_L1[i] = rack::math::clamp(ap_L1_base[i] * (fl + msl) + ap_L1_base[i], min_samps, max_samps);
			ap_L2[i] = rack::math::clamp(ap_L2_base[i] * (fl + msr) + ap_L2_base[i], min_samps, max_samps);
			ap_R1[i] = rack::math::clamp(ap_R1_base[i] * (fr + msr) + ap_R1_base[i], min_samps, max_samps);
			ap_R2[i] = rack::math::clamp(ap_R2_base[i] * (fr + msl) + ap_R2_base[i], min_samps, max_samps);
		}
		_diffuse[0].Set_Delays(&ap_L1[0]);
		_diffuse[1].Set_Delays(&ap_L2[0]);
		_diffuse[2].Set_Delays(&ap_R1[0]);
		_diffuse[3].Set_Delays(&ap_R2[0]);
	}
	//gain from 0 - 1 
	void Set_Gain(T g) {
		T _g = lerp(min_gain, max_gain, 0.f, 1.f, g);
		for (int i = 0; i < 4; ++i ) {
			float sw = (i % 2 == 0) ? 1.f : -1.f;
			_diffuse[i].Set_Feed_Gain(_g * sw);
		}
	}

	//stereo in thru 2 rounds of 4 tap allpass each, summed/avgd to mono
	void Stereo_Diffuse(T L, T R) {
		_diffuse[0].Push(L);
		_diffuse[0].process();
		T l1 = _diffuse[0].Pull_Sum();
		_diffuse[1].Push(l1);
		_diffuse[1].process();
		T l2 = _diffuse[1].Pull_Sum();

		_diffuse[2].Push(R);
		_diffuse[2].process();
		T r1 = _diffuse[2].Pull_Sum();
		_diffuse[3].Push(r1);
		_diffuse[3].process();
		T r2 = _diffuse[3].Pull_Sum();
		diffuse_sum = (l2 + r2) * 0.5f;
		stereo_out = FrameStereo<T, 2>(l2, r2);
	}
	T Pull_Mono() {
		return diffuse_sum;
	}
	FrameStereo<T, 2> Pull_Stereo() {
		return stereo_out;
	}
	//for arrays
	void Pull_Stereo(T* out) {
		out[0] = stereo_out[0];
		out[1] = stereo_out[1];
	}
	void Pull_Stereo(T* l, T* r) {
		*l = stereo_out[0];
		*r = stereo_out[1];
	}

};



