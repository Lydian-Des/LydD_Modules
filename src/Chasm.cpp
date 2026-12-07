#include "plugin.hpp"
#include "ReverbRoom.h"
#include "Lydapi/LydEnvelope.h"

#define MODULE_NAME ChasmModule
#define PANEL "Chasm_panel.svg"
#define HP 14


static const int maxPolyphony = 1;

using namespace LydD;

static const size_t INPUT_BUFFER_SPACE = 262144; 

struct ChasmModule : Module
{

    enum ParamIds {

        ENUMS(REVERB_SIZE_PARAM, 2),
        ENUMS(RSIZE_CV_PARAM, 2),
        ENUMS(MATERIAL_PARAM, 2),
        ENUMS(MAT_CV_PARAM, 2),
        DECAY_PARAM,
        DECAY_CV_PARAM,
        DROP_PARAM,
        SLAP_PARAM,
        WIGGLE_PARAM,
        WIGGLE_CV_PARAM,
        TIME_SCALE_SWITCH,
        HEAVE_SWITCH,
        GOOSE_SWITCH,
        DRY_PARAM,
        WET_PARAM,
        IN_GAIN_PARAM,
        DUCK_LEVEL_PARAM,
        DUCK_TIME_PARAM,
        DUCK_SLOPE_PARAM,
        DIRECT_PARAM,
        SMOOTH_PARAM,
        POST_FILT_PARAM,
        NUM_PARAMS
    };
    enum InputIds {
        ENUMS(AUDIO_INPUT, 2),
        ENUMS(REVERB_SIZE_INPUT, 2),
        ENUMS(MATERIAL_INPUT, 2),
        DECAY_INPUT,
        DROP_INPUT,
        SLAP_INPUT,
        WIGGLE_INPUT,
        DRY_INPUT,
        WET_INPUT,
        IN_GAIN_INPUT,
        DIRECT_INPUT,
        DUCK_LEVEL_INPUT,
        DUCK_TIME_INPUT,
        DUCK_SLOPE_INPUT,
        DUCKER_INPUT,
        NUM_INPUTS
    };
    enum OutputIds {
        ENUMS(AUDIO_OUTPUT, 2),
        TESTOUT,
        TESTOUT2,
        NUM_OUTPUTS
    };
    enum LightIds {
        ENUMS(KAB_LIGHTS, 33), //11 rgb lights
        NUM_LIGHTS
    };

    Kaballah_SDN<float, INPUT_BUFFER_SPACE> _FDN;
    rack::dsp::BiquadFilter deClick[2];
    LydD::Envelope::Couplable_Envelope<float> _ducker;
    LydD::Generator::simple_LFO<float> _les;
    LydD::Windower::SaturateCurve<float, 8192> _saturn;
    LydD::Filter::Multi_Channel_BiQuad_Filter<float, 2, LydD::Filter::BiQuad_Types::LOWPASS, float> _lodampfst;
    LydD::Filter::Multi_Channel_BiQuad_Filter<float, 2, LydD::Filter::BiQuad_Types::HIGHPASS, float> _hidampfst;
    rack::dsp::TTimer<rack::simd::float_4> lightTime[3];
    rack::dsp::SlewLimiter _size_slew[2];
    int loopCounter = 0;

    bool isinRoomSize[2] = {false, false};
    bool isinMat[2] = { false, false };
    bool isinDecay = false;
    bool isinDrop = false;
    bool isinSlap = false;
    bool isinWiggle = false;
    bool isinGain = false;
    bool isinDucklvl = false;
    bool isinDucktime = false;
    bool isinDuckslope = false;
    bool isinDuck = false;
    bool isinDryMix = false;
    bool isinWetMix = false;
    bool isinDirect = false;
    bool isinAudL = false;
    bool isinAudR = false;

    int heave = 0;
    bool goose = false;
 
    float roomSizePar[2] = { 0.f, 0.f };
    float cvAttRsize[2] = { 0.f, 0.f };
    float SizeL = 0.f;
    float SizeR = 0.f;
    float MAX_SIZE = 16384.f;
    float smooth = 0.f;
    float postFiltPar = 0.f;

    float materPar[2] = { 0.f, 0.f };
    float cvAttMat[2] = { 0.f, 0.f };
    float Spectra = 0.f;
    float BandWidth = 0.f;

    float decayPar = 0.f;
    float dropPar = 0.f; //pre-reverb pre-delay
    float slapPar = 0.f; //extra line added into the tank
    float wigglePar = 0.f;

    float ducklevelPar = 0.f;
    float ducktimePar = 0.f;
    float duckslopePar = 0.f;
    float slew_duck = 0.f;

    float inMixPar = 0.f;
    float dryMixPar = 0.f;
    float wetMixPar = 0.f;
    float directPar = 0.f;

    FrameStereo<float, 2> lastwet;
    FrameStereo<float, 2> ReverbOutput;
    FrameStereo<float, 2> directOutput;
    FrameStereo<float, 2> Dry;
    float Lwet = 0.f;
    float Rwet = 0.f;
    


    float colors[3][10] = { {1,0.6,0.4,0,0  ,0  ,0,0.4,0.6,0.4},
                            {0,0.4,0.6,1,0.6,0.4,0,0  ,0  ,0.2},
                            {0,0  ,0  ,0,0.4,0.6,1,0.6,0.4,0.4} };

    ChasmModule() {
        config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, NUM_LIGHTS);
        configParam(REVERB_SIZE_PARAM + 0, 0.015f, 1.f, 0.25f, "Room Size Left");
        configParam(REVERB_SIZE_PARAM + 1, 0.015f, 1.f, 0.25f, "Room Size Right");
        configParam(RSIZE_CV_PARAM + 0, -1.f, 1.f, 0.f, "Room Size CV");
        configParam(RSIZE_CV_PARAM + 1, -1.f, 1.f, 0.f, "Room Size CV");
        configParam(MATERIAL_PARAM + 0, 0.f, 1.f, 0.5f, "Spectrum");
        configParam(MATERIAL_PARAM + 1, 0.f, 1.f, 0.5f, "Absorbtion");
        configParam(MAT_CV_PARAM + 0, -1.f, 1.f, 0.f, "Spectrum CV");
        configParam(MAT_CV_PARAM + 1, -1.f, 1.f, 0.f, "Absorbtion CV");
        configParam(DECAY_PARAM, 0.f, 1.f, 0.4f, "Decay");
        configParam(DECAY_CV_PARAM, -1.f, 1.f, 0.f, "Decay CV");
        configParam(DROP_PARAM, 0.f, 2.f, 0.f, "Drop");
        configParam(SLAP_PARAM, 0.f, 2.f, 0.f, "Echo");
        configParam(WIGGLE_PARAM, 0.f, 1.f, 0.f, "Breathe");
        configParam(WIGGLE_CV_PARAM, -1.f, 1.f, 0.f, "Breathe CV");
        configParam(IN_GAIN_PARAM, 0.f, 2.f, 1.f, "Input Gain");
        configParam(DUCK_LEVEL_PARAM, 0.f, 2.f, 0.f, "Duck Gain");
        configParam(DUCK_TIME_PARAM, 0.f, 1.f, 0.5f, "Duck Time");
        configParam(DUCK_SLOPE_PARAM, 0.f, 1.f, 0.5f, "Duck Slope");
        configParam(DRY_PARAM, 0.f, 1.f, 0.5f, "Dry Mix");
        configParam(WET_PARAM, 0.f, 1.f, 0.5f, "Wet Mix");
        configParam(DIRECT_PARAM, 0.f, 1.f, 1.f, "Direct Path");
        configParam(SMOOTH_PARAM, 0.f, 1.f, 0.8f, "Smooth Size");
        configParam(POST_FILT_PARAM, 0.f, 1.f, 0.f, "Post Filter Mix");

        configSwitch(TIME_SCALE_SWITCH, 0.f, 2.f, 0.f, "Time-Scale");
        configSwitch(HEAVE_SWITCH, 0.f, 2.f, 0.f, "Heave");
        configSwitch(GOOSE_SWITCH, 0.f, 1.f, 0.f, "Goose");
        
        configInput(AUDIO_INPUT + 0, "Left Audio");
        configInput(AUDIO_INPUT + 1, "Right Audio");
        configInput(IN_GAIN_INPUT, "Input Gain");
        configInput(DRY_INPUT, "Dry");
        configInput(WET_INPUT, "Wet");
        configInput(REVERB_SIZE_INPUT + 0, "Size");
        configInput(REVERB_SIZE_INPUT + 1, "Size");
        configInput(MATERIAL_INPUT +0, "Spectra");
        configInput(MATERIAL_INPUT + 1, "Width / Reflection");
        configInput(DECAY_INPUT, "Decay");
        configInput(DROP_INPUT, "Drop");
        configInput(SLAP_INPUT, "Echo");
        configInput(WIGGLE_INPUT, "Breathe");
        configInput(DUCKER_INPUT, "Duck");
        configInput(DUCK_LEVEL_INPUT, "Duck Level");
        configInput(DUCK_TIME_INPUT, "Duck Time");
        configInput(DUCK_SLOPE_INPUT, "Duck Slope");
        configInput(DIRECT_INPUT, "Direct Path");

        configOutput(AUDIO_OUTPUT + 0, "Left Audio");
        configOutput(AUDIO_OUTPUT + 1, "Right Audio");



        _ducker.set_asr_mode(true);
        _size_slew[0].setRiseFall(10.f, 10.f);
        _size_slew[1].setRiseFall(10.f, 10.f);
        _saturn.preComputeCurve(_saturn.FULL);
    }

    

    void process(const ProcessArgs& args) override {
  
        if (loopCounter % 16 == 0) {
            checkInputs(args);          
            setParams(args);
        }
        if (loopCounter % 8 == 0) {
            setLights(args);
        }
        
        getDry();      
        processReverb(args);
        ducking(args);
        setOutputs(args);

        loopCounter++;
        if (loopCounter % INPUT_BUFFER_SPACE == 0) {
            loopCounter = 0;
        }
    }
    
    void getDry() {
        Dry[0] = isinAudL ? inputs[AUDIO_INPUT + 0].getVoltage(0) : 0.f;
        Dry[1] = isinAudR ? inputs[AUDIO_INPUT + 1].getVoltage(0) : Dry[0];
    }

    void processReverb(const ProcessArgs& args) {
   
        float sizel = _size_slew[0].process(args.sampleTime, SizeL);
        float sizer = _size_slew[1].process(args.sampleTime, SizeR);
        dropPar = params[DROP_PARAM].value;
        float dropIn = isinDrop ? inputs[DROP_INPUT].getVoltage(0) / 5.f : 0.f;
        dropPar = rack::math::clamp(dropPar + dropIn, 0.f, 2.f);
        dropPar *= 0.5f;
        _FDN.Set_Size(sizel, sizer, dropPar);

        slapPar = params[SLAP_PARAM].value;
        float slapIn = isinSlap ? inputs[SLAP_INPUT].getVoltage(0) / 5.f : 0.f;
        slapPar = rack::math::clamp(slapPar + slapIn, 0.f, 2.f);
        slapPar *= 0.5f;
        _FDN.Drop_Floor(slapPar * 0.5f, slapPar);

        inMixPar = params[IN_GAIN_PARAM].value;
        float sndIn = isinGain ? inputs[IN_GAIN_INPUT].getVoltage(0) / 5.f : 0.f;
        inMixPar = rack::math::clamp(inMixPar + sndIn, 0.f, 2.f);
        //inMixPar *=  0.5f;

        _FDN.Speak(Dry * inMixPar);
        _FDN.process();          
        ReverbOutput = _FDN.Listen();
        directOutput = _FDN.Pull_Direct_Path();
    }

    void ducking(const ProcessArgs& args) {
        ducklevelPar = params[DUCK_LEVEL_PARAM].value;
        ducklevelPar += (isinDucklvl) ? inputs[DUCK_LEVEL_INPUT].getVoltage(0) / 5.f : 0.f;
        ducklevelPar = rack::math::clamp(ducklevelPar, 0.f, 2.f);
        ducktimePar = params[DUCK_TIME_PARAM].value * 2.f + 0.02f;
        ducktimePar += (isinDucktime) ? inputs[DUCK_TIME_INPUT].getVoltage(0) / 5.f : 0.f;
        ducktimePar = rack::math::clamp(ducktimePar, 0.02f, 2.f);
        duckslopePar = params[DUCK_SLOPE_PARAM].value;
        duckslopePar += (isinDuckslope) ? inputs[DUCK_SLOPE_INPUT].getVoltage(0) / 5.f : 0.f;
        duckslopePar = rack::math::clamp(duckslopePar, 0.01f, 1.f);
        _ducker.setProportionalTime(ducktimePar, duckslopePar);

        float duckIn = isinDuck ? inputs[DUCKER_INPUT].getVoltage(0) : 0.f;
        _ducker.trigger(duckIn >= 0.5f, args.sampleTime);
        _ducker.process(args.sampleTime);
        slew_duck = rack::math::clamp(_ducker.getEnvelope() * ducklevelPar, 0.f, 2.f);
        outputs[TESTOUT].setVoltage(_FDN.Decay, 0);
    }

    void setOutputs(const ProcessArgs& args) {

        float oL = wetMixPar * ReverbOutput[0];
        float oR = wetMixPar * ReverbOutput[1];
        float dL = directPar * directOutput[0];
        float dR = directPar * directOutput[1];
        Lwet = oL + dL;
        Rwet = oR + dR;
        FrameStereo<float, 2> wetCoup(Lwet, Rwet);
        FrameStereo<float, 2> postfil = _lodampfst.process(wetCoup);
        postfil = _hidampfst.process(postfil);
        FrameStereo<float, 2> lrpo = base_crossfade(wetCoup, postfil, postFiltPar);
        float Ldu = lrpo[0];
        float Rdu = lrpo[1];
        if (slew_duck >= 1.f) {
            Ldu = base_crossfade(Ldu, _saturn.applyCurve(Ldu , 0.f), slew_duck - 1.f);
            Rdu = base_crossfade(Rdu, _saturn.applyCurve(Rdu , 0.f), slew_duck - 1.f);
        }
        float duck_amt = (goose) ? slew_duck : (1.f - slew_duck);
        Ldu *= duck_amt;
        Rdu *= duck_amt;


        float L = (dryMixPar * Dry[0]) + (Ldu);
        L = deClick[0].process(L);
        float R = (dryMixPar * Dry[1]) + (Rdu);
        R = deClick[1].process(R);

        outputs[AUDIO_OUTPUT + 0].setVoltage(L, 0);
        outputs[AUDIO_OUTPUT + 1].setVoltage(R, 0);


        
    }

    void Set_Band(float center_cut, float band, float sr) {
        float bnd = rack::math::clamp(band, 40.f, 10000.f);
        float loff = rack::math::clamp(center_cut + (bnd / 2.f), 20.f, 10000.f) / sr;
        float hiff = rack::math::clamp(center_cut - (bnd / 2.f), 20.f, 10000.f) / sr;
        float bw = lerp(_inv_sqrt_2, 1.f, 0.f, 8000.f, band); //might need tweaking
        float q = lerp(1.23f, _inv_sqrt_2, 0.f, 8000.f, band); //width go up, q go down
        _lodampfst.setParameters(loff, q, bw);
        _hidampfst.setParameters(hiff, q, bw  * 0.7f);
    }


    void checkInputs(const ProcessArgs& args) {
        for (int s = 0; s < 2; ++s) {
            isinRoomSize[s] = inputs[REVERB_SIZE_INPUT + s].isConnected();
            isinMat[s] = inputs[MATERIAL_INPUT + s].isConnected();
        }       
        isinDecay = inputs[DECAY_INPUT].isConnected();
        isinGain = inputs[IN_GAIN_INPUT].isConnected();
        isinDucklvl = inputs[DUCK_LEVEL_INPUT].isConnected();
        isinDucktime = inputs[DUCK_TIME_INPUT].isConnected();
        isinDuckslope = inputs[DUCK_SLOPE_INPUT].isConnected();
        isinDuck = inputs[DUCKER_INPUT].isConnected();
        isinDryMix = inputs[DRY_INPUT].isConnected();
        isinWetMix = inputs[WET_INPUT].isConnected();
        isinDirect = inputs[DIRECT_INPUT].isConnected();
        isinDrop = inputs[DROP_INPUT].isConnected();
        isinSlap = inputs[SLAP_INPUT].isConnected();
        isinWiggle = inputs[WIGGLE_INPUT].isConnected();
        isinAudL = inputs[AUDIO_INPUT + 0].isConnected();
        isinAudR = inputs[AUDIO_INPUT + 1].isConnected();
    }
    
    void setParams(const ProcessArgs& args) {

        heave = params[HEAVE_SWITCH].value;
        goose = params[GOOSE_SWITCH].value;

        float roomIn[2] = { 0,0 };
        float matIn[2] = { 0,0 };
        for (int s = 0; s < 2; ++s) {

            cvAttMat[s] = params[MAT_CV_PARAM + s].value;
            materPar[s] = params[MATERIAL_PARAM + s].value;
            matIn[s] = isinMat[s] ? inputs[MATERIAL_INPUT + s].getVoltage(0) / 5.f : 0.f;
            matIn[s] *= cvAttMat[s];

            cvAttRsize[s] = params[RSIZE_CV_PARAM + s].value;
            roomSizePar[s] = params[REVERB_SIZE_PARAM + s].value;
            roomIn[s] = isinRoomSize[s] ? inputs[REVERB_SIZE_INPUT + s].getVoltage(0) : (s != 0) ? roomIn[s - 1] : 0.f;
            roomIn[s] *= cvAttRsize[s] * 0.1f;
            roomIn[s] += roomSizePar[s];
        }
        float roommetersL = roomIn[0] * roomIn[0];
        SizeL = lerp(0.01f, 4.f, 0.f, 1.f, roommetersL);
        SizeL = rack::math::clamp(SizeL, 0.005f, 4.f);
        float roommetersR = roomIn[1] * roomIn[1];
        SizeR = lerp(0.01f, 4.f, 0.f, 1.f, roommetersR);
        SizeR = rack::math::clamp(SizeR, 0.005f, 4.f);

        decayPar = params[DECAY_PARAM].value;
        float decayIn = isinDecay ? inputs[DECAY_INPUT].getVoltage(0) / 5.f : 0.f;
        decayIn *= params[DECAY_CV_PARAM].value;
        decayPar = rack::math::clamp(decayPar + decayIn, 0.f, 1.f);
        _FDN.Set_Decay(decayPar);

        float material = rack::math::clamp(materPar[0] + matIn[0], 0.f, 1.f);
        material *= material;
        Spectra = material;
        float bandwid = rack::math::clamp(materPar[1] + matIn[1], 0.f, 1.f);
        BandWidth = bandwid;
        material *= 1500.f;
        material += 500.f;
        bandwid *= 8000.f;
        Set_Band(material, bandwid, args.sampleRate);
        _FDN.Set_Band_Damp(material - 300.f, bandwid, args.sampleRate);

        postFiltPar = params[POST_FILT_PARAM].value;

        dryMixPar = params[DRY_PARAM].value;
        float DryMixIn = isinDryMix ? inputs[DRY_INPUT].getVoltage(0) / 5.f : 0.f;
        dryMixPar = rack::math::clamp((dryMixPar + DryMixIn), 0.f, 1.f);

        wetMixPar = params[WET_PARAM].value;
        float WetMixIn = isinWetMix ? inputs[WET_INPUT].getVoltage(0) / 5.f : 0.f;
        wetMixPar = rack::math::clamp((wetMixPar + WetMixIn), 0.f, 1.f);

        float dpar = params[DIRECT_PARAM].value;
        float din = isinDirect ? inputs[DIRECT_INPUT].getVoltage(0) / 5.f : 0.f;
        directPar = rack::math::clamp(dpar + din, 0.f, 1.f);

        wigglePar = params[WIGGLE_PARAM].value;
        float wigIn = isinWiggle ? inputs[WIGGLE_INPUT].getVoltage(0) / 5.f : 0.f;
        wigglePar = rack::math::clamp(wigglePar + wigIn, 0.f, 1.f);
        float wgain = normalCurve(0.f, 1.f, wigglePar, 0.89f);
        float wfreq = 0.f;
        float wcur = 0.f;
        switch (heave) {
        case 0: {
            wfreq = -0.3f;
            wcur = 0.7f;
            break;
        }
        case 1: {
            wfreq = 0.4f;
            wcur = -0.4f;
            break;
        }
        case 2: {

            wfreq = 3.f;
            wcur = -0.9f;
            break;
        }
        }
        _FDN.Set_Mod_Pars(wfreq, wgain, wcur);

        
        switch (int(params[TIME_SCALE_SWITCH].value)) {
        case 0: {
            MAX_SIZE = 8192.f;
            break;
        }
        case 1: {
            MAX_SIZE = 32768.f;
            break;
        }
        case 2: {
            MAX_SIZE = float(INPUT_BUFFER_SPACE);
            break;
        }
        }
        _FDN.set_time_scale(MAX_SIZE / 2);

        smooth = params[SMOOTH_PARAM].value;
        smooth = lerp(2.f, 25.f, 1.f, 0.f, smooth);
        _size_slew[0].setRiseFall(smooth, smooth);
        _size_slew[1].setRiseFall(smooth, smooth);

        deClick[0].setParameters(deClick[0].Type::LOWPASS, 0.2267f, 1.f, 1.f);
        deClick[1].setParameters(deClick[1].Type::LOWPASS, 0.2267f, 1.f, 1.f);
    }

    rack::simd::float_4 seph_phase[2];
    void setLights(const ProcessArgs& args) {

        rack::simd::float_4 sgrp1{ _FDN.mouth_dists[0] ,_FDN.mouth_dists[1],
                                      _FDN.mouth_dists[2], _FDN.mouth_dists[3] };
        sgrp1 = SampleToFreq(sgrp1, args.sampleRate);
        incrementPhase(sgrp1 * 0.5f, args.sampleRate, &seph_phase[0]);
        rack::simd::float_4 sgrp2{ _FDN.mouth_dists[4] ,_FDN.mouth_dists[5],
                                      _FDN.mouth_dists[6], _FDN.mouth_dists[7] };
        sgrp2 = SampleToFreq(sgrp2, args.sampleRate);
        incrementPhase(sgrp2 * 0.5f, args.sampleRate, &seph_phase[1]);

        outputs[TESTOUT2].setVoltage(sgrp1[0], 0);


        rack::simd::float_4 lgrp1 = rack::simd::sin(seph_phase[0]) * 0.5f + 0.5f;
        rack::simd::float_4 lgrp2 = rack::simd::sin(seph_phase[1]) * 0.5f + 0.5f;
        float modgrnL = _FDN.modL / 150.f;
        float modgrnR = _FDN.modR / 150.f;
        lights[KAB_LIGHTS + (1 * 3)].setBrightness(lgrp1[0]);
        lights[KAB_LIGHTS + (1 * 3) + 1].setBrightness(decayPar);
        lights[KAB_LIGHTS + (1 * 3) + 2].setBrightness(lgrp1[0] * 0.4f);

        lights[KAB_LIGHTS + (2 * 3)].setBrightness(lgrp1[1] * 0.6f);
        lights[KAB_LIGHTS + (2 * 3) + 1].setBrightness(modgrnL);
        lights[KAB_LIGHTS + (2 * 3) + 2].setBrightness(lgrp1[1] * 0.4f);

        lights[KAB_LIGHTS + (3 * 3)].setBrightness(lgrp1[2] * 0.4f);
        lights[KAB_LIGHTS + (3 * 3) + 1].setBrightness(modgrnR);
        lights[KAB_LIGHTS + (3 * 3) + 2].setBrightness(lgrp1[2]);

        lights[KAB_LIGHTS + (5 * 3)].setBrightness(lgrp1[3]);
        lights[KAB_LIGHTS + (5 * 3) + 1].setBrightness(modgrnL);
        lights[KAB_LIGHTS + (5 * 3) + 2].setBrightness(lgrp1[3]);

        lights[KAB_LIGHTS + (6 * 3)].setBrightness(lgrp2[0]);
        lights[KAB_LIGHTS + (6 * 3) + 1].setBrightness(modgrnR);
        lights[KAB_LIGHTS + (6 * 3) + 2].setBrightness(lgrp2[0] * 0.3f);
        
        lights[KAB_LIGHTS + (7 * 3)].setBrightness(lgrp2[1] * 0.4f);
        lights[KAB_LIGHTS + (7 * 3) + 1].setBrightness(modgrnL);
        lights[KAB_LIGHTS + (7 * 3) + 2].setBrightness(lgrp2[1] * 0.7f);

        lights[KAB_LIGHTS + (8 * 3)].setBrightness(lgrp2[2] * 0.7f);
        lights[KAB_LIGHTS + (8 * 3) + 1].setBrightness(modgrnR);
        lights[KAB_LIGHTS + (8 * 3) + 2].setBrightness(lgrp2[2] * 0.3f);

        lights[KAB_LIGHTS + (9 * 3)].setBrightness(lgrp2[3]);
        lights[KAB_LIGHTS + (9 * 3) + 1].setBrightness(decayPar);
        lights[KAB_LIGHTS + (9 * 3) + 2].setBrightness(lgrp2[3]);

        lights[KAB_LIGHTS + (0 * 3)].setBrightness(directPar);
        lights[KAB_LIGHTS + (0 * 3) + 1].setBrightness(Spectra);
        lights[KAB_LIGHTS + (0 * 3) + 2].setBrightness(BandWidth);
    
        lights[KAB_LIGHTS + (4 * 3)].setBrightness(dropPar);
        lights[KAB_LIGHTS + (4 * 3) + 1].setBrightness(0.05f);
        lights[KAB_LIGHTS + (4 * 3) + 2].setBrightness(slapPar);
    
        float duck_pl = 1.f - slew_duck;
        float duck_b = rack::math::clamp(duck_pl, 0.f, 1.f);
        float duck_r = (duck_pl < 0.f) ? abs(duck_pl) : 0.f;
        lights[KAB_LIGHTS + (10 * 3)].setBrightness(duck_r);
        lights[KAB_LIGHTS + (10 * 3) + 1].setBrightness(0.01f);
        lights[KAB_LIGHTS + (10 * 3) + 2].setBrightness(duck_b);
    }

    

    void onReset(const ResetEvent& e) override {
        _FDN.clear();
        for (int l = 0; l < 2; ++l) {
            ReverbOutput[l] = 0.f;
        }
        Module::onReset(e);
    }


    /*json_t* dataToJson() override {
        json_t* rootJ = json_object();
        return rootJ;
    }

    void dataFromJson(json_t* rootJ) override {

    }*/

};

using namespace LydD::Components;

struct Seph0Light : TColorSVGLight_Stroke {
    Seph0Light() {
        this->setSvg(Svg::load(asset::plugin(pluginInstance, "res/ChasmLights/seph_0.svg")));
    }
};

struct Seph1Light : TColorSVGLight_Stroke {
    Seph1Light() {
        this->setSvg(Svg::load(asset::plugin(pluginInstance, "res/ChasmLights/seph_1.svg")));
    }
};

struct Seph2Light : TColorSVGLight_Stroke {
    Seph2Light() {
        this->setSvg(Svg::load(asset::plugin(pluginInstance, "res/ChasmLights/seph_2.svg")));
    }
};

struct Seph3Light : TColorSVGLight_Stroke {
    Seph3Light() {
        this->setSvg(Svg::load(asset::plugin(pluginInstance, "res/ChasmLights/seph_3.svg")));
    }
};

struct Seph4Light : TColorSVGLight_Stroke {
    Seph4Light() {
        this->setSvg(Svg::load(asset::plugin(pluginInstance, "res/ChasmLights/seph_4.svg")));
    }
};

struct Seph5Light : TColorSVGLight_Stroke {
    Seph5Light() {
        this->setSvg(Svg::load(asset::plugin(pluginInstance, "res/ChasmLights/seph_5.svg")));
    }
};

struct Seph6Light : TColorSVGLight_Stroke {
    Seph6Light() {
        this->setSvg(Svg::load(asset::plugin(pluginInstance, "res/ChasmLights/seph_6.svg")));
    }
};

struct Seph7Light : TColorSVGLight_Stroke {
    Seph7Light() {
        this->setSvg(Svg::load(asset::plugin(pluginInstance, "res/ChasmLights/seph_7.svg")));
    }
};

struct Seph8Light : TColorSVGLight_Stroke {
    Seph8Light() {
        this->setSvg(Svg::load(asset::plugin(pluginInstance, "res/ChasmLights/seph_8.svg")));
    }
};

struct Seph9Light : TColorSVGLight_Stroke {
    Seph9Light() {
        this->setSvg(Svg::load(asset::plugin(pluginInstance, "res/ChasmLights/seph_9.svg")));
    }
};

struct Seph10Light : TColorSVGLight_Stroke {
    Seph10Light() {
        this->setSvg(Svg::load(asset::plugin(pluginInstance, "res/ChasmLights/seph_10.svg")));
    }
};


struct ChasmPanelWidget : ModuleWidget {

    //include struct for logo here so it has modules name
    #include "Theme/LogoLight.h"

    ChasmPanelWidget(ChasmModule* module) {
        setModule(module);

		setPanel(APP->window->loadSvg(asset::plugin(pluginInstance, "res/Chasm_panel.svg")));

		addChild(createWidget<ScrewSilver>(Vec(15, 0)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 30, 0)));
		addChild(createWidget<ScrewSilver>(Vec(15, 365)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 30, 365)));

        addChild(createLightCentered<Seph0Light>(Vec(105, 235), module, ChasmModule::KAB_LIGHTS + 0));
        addChild(createLightCentered<Seph1Light>(Vec(105, 210), module, ChasmModule::KAB_LIGHTS + 3));
        addChild(createLightCentered<Seph2Light>(Vec(83.5, 197.5), module, ChasmModule::KAB_LIGHTS + 6));
        addChild(createLightCentered<Seph3Light>(Vec(126.5, 197.5), module, ChasmModule::KAB_LIGHTS + 9));
        addChild(createLightCentered<Seph4Light>(Vec(105, 185.5), module, ChasmModule::KAB_LIGHTS + 12));
        addChild(createLightCentered<Seph5Light>(Vec(83.5, 173), module, ChasmModule::KAB_LIGHTS + 15));
        addChild(createLightCentered<Seph6Light>(Vec(126.5, 173), module, ChasmModule::KAB_LIGHTS + 18));
        addChild(createLightCentered<Seph7Light>(Vec(83.5, 148), module, ChasmModule::KAB_LIGHTS + 21));
        addChild(createLightCentered<Seph8Light>(Vec(126.5, 148), module, ChasmModule::KAB_LIGHTS + 24));
        addChild(createLightCentered<Seph9Light>(Vec(105, 136), module, ChasmModule::KAB_LIGHTS + 27));
        addChild(createLightCentered<Seph10Light>(Vec(105, 160.5), module, ChasmModule::KAB_LIGHTS + 30));


        addParam(createParam<LargePurpleKnob>(Vec(8.22, 86.80), module, ChasmModule::REVERB_SIZE_PARAM + 0));
        addParam(createParam<LargePurpleKnob>(Vec(53.64, 42.38), module, ChasmModule::REVERB_SIZE_PARAM + 1));
        addParam(createParam<Trimpot>(Vec(18.37, 56.10), module, ChasmModule::RSIZE_CV_PARAM + 0));
        addParam(createParam<Trimpot>(Vec(71.10, 102.60), module, ChasmModule::RSIZE_CV_PARAM + 1));
        addParam(createParam<PurpleKnob>(Vec(124.79, 42.64), module, ChasmModule::DECAY_PARAM));
        addParam(createParam<Trimpot>(Vec(116.70, 79.24), module, ChasmModule::DECAY_CV_PARAM));
        addParam(createParam<PurpleKnob>(Vec(156.24, 67.19), module, ChasmModule::WIGGLE_PARAM));
        addParam(createParam<Trimpot>(Vec(186.71, 45.58), module, ChasmModule::WIGGLE_CV_PARAM));
        addParam(createParam<PurpleKnob>(Vec(10.31, 155.43), module, ChasmModule::MATERIAL_PARAM + 0));
        addParam(createParam<PurpleKnob>(Vec(10.31, 201.63), module, ChasmModule::MATERIAL_PARAM + 1));
        addParam(createParam<Trimpot>(Vec(48.57, 135.85), module, ChasmModule::POST_FILT_PARAM));
        addParam(createParam<Trimpot>(Vec(48.57, 169.95), module, ChasmModule::MAT_CV_PARAM + 0));
        addParam(createParam<Trimpot>(Vec(48.57, 216.29), module, ChasmModule::MAT_CV_PARAM + 1));
        addParam(createParam<SmallPurpleKnob>(Vec(153.22, 109.75), module, ChasmModule::DROP_PARAM));
        addParam(createParam<SmallPurpleKnob>(Vec(184.37, 109.75), module, ChasmModule::SLAP_PARAM));
        
        addParam(createParam<SmallPurpleKnob>(Vec(153.22, 236.36), module, ChasmModule::DUCK_LEVEL_PARAM));
        addParam(createParam<SmallPurpleKnob>(Vec(153.22, 203.58), module, ChasmModule::DUCK_TIME_PARAM));
        addParam(createParam<SmallPurpleKnob>(Vec(153.22, 170.80), module, ChasmModule::DUCK_SLOPE_PARAM));
        addParam(createParam<SmallPurpleKnob>(Vec(114.11, 283.31), module, ChasmModule::DIRECT_PARAM));
        addParam(createParam<SmallPurpleKnob>(Vec(42.49, 246.89), module, ChasmModule::DRY_PARAM));
        addParam(createParam<SmallPurpleKnob>(Vec(78.31, 246.89), module, ChasmModule::WET_PARAM));
        addParam(createParam<SmallPurpleKnob>(Vec(6.62, 246.89), module, ChasmModule::IN_GAIN_PARAM));
        addParam(createParam<RectangularSwitch>(Vec(121.64, 104.82), module, ChasmModule::TIME_SCALE_SWITCH));
        addParam(createParam<RectangularSwitch>(Vec(166.344, 31.184), module, ChasmModule::HEAVE_SWITCH));
        addParam(createParam<RectangularSwitch_2s>(Vec(125.99, 236.78), module, ChasmModule::GOOSE_SWITCH));
        addParam(createParam<ScrewPot>(Vec(50, 118), module, ChasmModule::SMOOTH_PARAM));



        addInput(createInput<PurplePort>(Vec(144.57, 311.11), module, ChasmModule::AUDIO_INPUT + 0));
        addInput(createInput<PurplePort>(Vec(179.80, 311.11), module, ChasmModule::AUDIO_INPUT + 1));
        addInput(createInput<PurplePort>(Vec(6.44, 311.11), module, ChasmModule::REVERB_SIZE_INPUT + 0));
        addInput(createInput<PurplePort>(Vec(41.67, 311.11), module, ChasmModule::REVERB_SIZE_INPUT + 1));
        addInput(createInput<PurplePort>(Vec(6.44, 344.11), module, ChasmModule::MATERIAL_INPUT + 0));
        addInput(createInput<PurplePort>(Vec(41.67, 344.11), module, ChasmModule::MATERIAL_INPUT + 1));
        addInput(createInput<PurplePort>(Vec(78.29, 311.11), module, ChasmModule::DECAY_INPUT));
        addInput(createInput<PurplePort>(Vec(78.29, 344.11), module, ChasmModule::WIGGLE_INPUT));

        addInput(createInput<SmallSilverPort>(Vec(156.56, 142.64), module, ChasmModule::DROP_INPUT));
        addInput(createInput<SmallSilverPort>(Vec(187.60, 142.64), module, ChasmModule::SLAP_INPUT));

        addInput(createInput<PurplePort>(Vec(6.44, 279.57), module, ChasmModule::IN_GAIN_INPUT));
        addInput(createInput<PurplePort>(Vec(41.67, 279.57), module, ChasmModule::DRY_INPUT));
        addInput(createInput<PurplePort>(Vec(78.49, 279.57), module, ChasmModule::WET_INPUT));
        addInput(createInput<SmallSilverPort>(Vec(113.73, 326.11), module, ChasmModule::DIRECT_INPUT));
        
        addInput(createInput<SmallSilverPort>(Vec(186.90, 239.71), module, ChasmModule::DUCK_LEVEL_INPUT));
        addInput(createInput<SmallSilverPort>(Vec(186.90, 206.93), module, ChasmModule::DUCK_TIME_INPUT));
        addInput(createInput<SmallSilverPort>(Vec(186.9, 174.15), module, ChasmModule::DUCK_SLOPE_INPUT));

        addInput(createInput<PurplePort>(Vec(179.80, 279.57), module, ChasmModule::DUCKER_INPUT));


        addOutput(createOutput<PurplePort>(Vec(144.57, 344.11), module, ChasmModule::AUDIO_OUTPUT + 0));
        addOutput(createOutput<PurplePort>(Vec(179.80, 344.11 ), module, ChasmModule::AUDIO_OUTPUT + 1));
        addOutput(createOutput<PurplePort>(Vec(14, 16), module, ChasmModule::TESTOUT));
        addOutput(createOutput<PurplePort>(Vec(35, 16), module, ChasmModule::TESTOUT2));
        if (module) {  
            //must be called 'logoPos'for all modules 
            Vec logoPos = Vec(((15.f * HP) / 2.f), 363.f);
            ChasmModule* module = dynamic_cast<ChasmModule*>(this->module);
            assert(module);
            #include "Theme/LogoChild.h"
        }

    }

};

Model* modelChasm = createModel<ChasmModule, ChasmPanelWidget>("Chasm-Reverb");