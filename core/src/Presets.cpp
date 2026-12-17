// SPDX-License-Identifier: MIT
#include "pathogen/Presets.h"


namespace pathogen {

namespace {

#define PRESET(var) const PresetValue var[] =
#define COUNT(var) (int)(sizeof(var) / sizeof(var[0]))

// Defaults (see Params.h): two saws, LP24 at 96, reso 24, short envelopes, poly.
const PresetValue kInit[] = {{Volume, 100}};

PRESET(kBrass){
    {ChorusMix, 40},
    {Osc2Detune, 45}, {Cutoff, 62}, {Resonance, 10}, {FilterEnvAmt, 38}, {VelFilter, 20},
    {FEnvAttack, 60}, {FEnvDecay, 85}, {FEnvSustain, 60}, {FEnvRelease, 60},
    {AEnvAttack, 40}, {AEnvSustain, 110}, {AEnvRelease, 60}, {PanSpread, 60},
};

PRESET(kAcid){
    {VoiceMode, kMono}, {Glide, 25}, {OscBalance, -64}, {Cutoff, 38}, {Resonance, 112},
    {FilterEnvAmt, 52}, {FEnvDecay, 62}, {FEnvSustain, 0}, {FEnvRelease, 40}, {VelFilter, 30},
    {AEnvDecay, 80}, {AEnvSustain, 90}, {AEnvRelease, 30}, {Drive, 70}, {KeyTrack, 20},
};

PRESET(kSyncScream){
    {DelayMix, 35}, {DelayTime, 3}, {DelayFeedback, 45},
    {Volume, 120},
    {VoiceMode, kLegato}, {Glide, 20}, {Osc2Sync, 1}, {Osc2Semi, 19}, {OscBalance, 50},
    {Osc2Fm, 20}, {Cutoff, 92}, {Resonance, 30}, {FilterEnvAmt, 25}, {Drive, 40},
    {LfoPitch, 14}, {LfoRate, 82}, {AEnvRelease, 50},
};

PRESET(kPad){
    {ChorusMix, 60}, {DelayMix, 30}, {DelayTime, 4}, {DelayFeedback, 60}, {DelayTone, 60},
    {Osc1Shape, 110}, {Osc2Shape, 50}, {Osc2Semi, 12}, {Osc2Detune, 40},
    {LfoPw, 70}, {LfoRate, 45}, {LfoSync, 0}, {LfoCutoff, 8},
    {AEnvAttack, 95}, {AEnvDecay, 90}, {AEnvSustain, 110}, {AEnvRelease, 100},
    {Cutoff, 72}, {Resonance, 20}, {FilterEnvAmt, 15},
    {FEnvAttack, 100}, {FEnvDecay, 100}, {FEnvSustain, 60}, {FEnvRelease, 100}, {PanSpread, 127},
};

PRESET(kSubBass){
    {Volume, 115},
    {VoiceMode, kMono}, {Osc1Shape, 20}, {OscBalance, -40}, {SubLevel, 90}, {Cutoff, 52},
    {Resonance, 20}, {FilterEnvAmt, 30}, {FEnvDecay, 55}, {FEnvSustain, 20},
    {AEnvDecay, 80}, {AEnvSustain, 120}, {AEnvRelease, 25}, {Drive, 30}, {VelFilter, 15},
};

PRESET(kGlassBell){
    {DelayMix, 40}, {DelayTime, 5}, {DelayFeedback, 55},
    {Volume, 110},
    {Osc1Shape, 0}, {Osc1Semi, 21}, {Osc2Shape, 0}, {OscBalance, 63}, {Osc2Fm, 30},
    {Mod1Src, kSrcAEnv}, {Mod1Dst, kDstFm}, {Mod1Amt, 50}, {Mod2Src, kSrcVelocity}, {Mod2Dst, kDstFm}, {Mod2Amt, 20},
    {Cutoff, 115}, {Resonance, 0}, {FilterEnvAmt, 0}, {KeyTrack, 0},
    {AEnvDecay, 105}, {AEnvSustain, 0}, {AEnvRelease, 100}, {VelAmp, 90}, {PanSpread, 90},
};

PRESET(kHollowPluck){
    {DelayMix, 30}, {DelayTime, 3}, {DelayFeedback, 35},
    {Volume, 118},
    {Osc1Shape, 32}, {Osc2Shape, 127}, {Osc2Pw, 60}, {Osc2Semi, 12}, {OscBalance, -10},
    {Cutoff, 55}, {Resonance, 50}, {FilterEnvAmt, 45}, {FEnvDecay, 60}, {FEnvSustain, 0},
    {FEnvRelease, 50}, {AEnvDecay, 85}, {AEnvSustain, 0}, {AEnvRelease, 60}, {KeyTrack, 50},
    {PanSpread, 80},
};

PRESET(kMutantStab){
    {Volume, 110},
    {Osc2Semi, 7}, {Osc2Detune, 60}, {SubLevel, 60}, {Cutoff, 70}, {Resonance, 40},
    {FilterEnvAmt, 40}, {FEnvDecay, 66}, {FEnvSustain, 10}, {AEnvDecay, 75}, {AEnvSustain, 30},
    {AEnvRelease, 50}, {Drive, 50},
};

PRESET(kWobble){
    {VoiceMode, kMono}, {SubLevel, 80}, {Osc2Detune, 30}, {Cutoff, 45}, {Resonance, 85},
    {Drive, 60}, {FilterEnvAmt, 0}, {LfoShape, kLfoTri}, {LfoRate, 85}, {LfoCutoff, 50},
    {AEnvSustain, 127}, {AEnvRelease, 30},
};

PRESET(kWindChoir){
    {ChorusMix, 50}, {DelayMix, 35}, {DelayTime, 6}, {DelayFeedback, 70}, {DelayTone, 50},
    {Osc1Shape, 32}, {Osc2Shape, 32}, {Osc2Semi, 12}, {NoiseLevel, 70}, {FilterMode, kBP},
    {Cutoff, 80}, {Resonance, 90}, {FilterEnvAmt, 0}, {LfoCutoff, 25}, {LfoRate, 35}, {LfoSync, 0},
    {AEnvAttack, 100}, {AEnvSustain, 120}, {AEnvRelease, 100}, {PanSpread, 127},
};

PRESET(kSquareLead){
    {DelayMix, 30}, {DelayTime, 2}, {DelayFeedback, 40},
    {Volume, 118},
    {VoiceMode, kLegato}, {Glide, 30}, {Osc1Shape, 127}, {Osc1Pw, 20}, {Osc2Shape, 127},
    {Osc2Semi, 12}, {OscBalance, -20}, {LfoPitch, 15}, {LfoRate, 85}, {Cutoff, 95},
    {Resonance, 30}, {Drive, 25},
};

PRESET(kPwmStrings){
    {ChorusMix, 70}, {ChorusDepth, 80},
    {Volume, 88},
    {Osc1Shape, 127}, {Osc1Pw, 40}, {Osc2Shape, 127}, {Osc2Pw, 40}, {Osc2Detune, 50},
    {LfoPw, 80}, {LfoRate, 60}, {LfoSync, 0}, {AEnvAttack, 70}, {AEnvDecay, 90},
    {AEnvSustain, 115}, {AEnvRelease, 85}, {Cutoff, 85}, {Resonance, 10}, {FilterEnvAmt, 10},
    {FEnvAttack, 60}, {KeyTrack, 40}, {PanSpread, 127},
};

PRESET(kRingFever){
    {Volume, 92},
    {Osc2Sync, 1}, {Osc2Fm, 90}, {Osc2Semi, 5}, {OscBalance, 30}, {Cutoff, 100},
    {Resonance, 40}, {Drive, 60}, {AEnvDecay, 80}, {AEnvSustain, 70},
};

PRESET(kOrgan){
    {Volume, 84},
    {Osc1Shape, 0}, {Osc2Shape, 0}, {Osc2Semi, 12}, {SubLevel, 60}, {SubShape, 1},
    {Cutoff, 127}, {Resonance, 0}, {FilterEnvAmt, 0}, {AEnvAttack, 10}, {AEnvDecay, 0},
    {AEnvSustain, 127}, {AEnvRelease, 20}, {VelAmp, 0}, {LfoPitch, 6}, {LfoRate, 92},
};

PRESET(kDarkDrone){
    {Volume, 88},
    {Osc1Semi, -12}, {Osc2Shape, 127}, {Osc2Semi, -5}, {Osc2Detune, 70}, {SubLevel, 80},
    {Cutoff, 50}, {Resonance, 70}, {FilterEnvAmt, 0}, {LfoCutoff, 20}, {LfoRate, 30},
    {LfoSync, 0}, {Drive, 40}, {AEnvAttack, 90}, {AEnvSustain, 127}, {AEnvRelease, 110},
    {PanSpread, 100},
};

PRESET(kSwarm){
    {ChorusMix, 30}, {DelayMix, 25}, {DelayTime, 4},
    {VoiceMode, kLegato}, {Unison, 4}, {UnisonDetune, 58}, {Glide, 18}, {Osc2Semi, 12}, {Osc2Detune, 35},
    {Cutoff, 92}, {Resonance, 20}, {FilterEnvAmt, 18}, {Drive, 30}, {PanSpread, 127},
    {AEnvRelease, 55}, {Volume, 108},
};

PRESET(kContagionArp){
    {DelayMix, 40}, {DelayTime, 3}, {DelayFeedback, 50}, {DelayTone, 60},
    {ArpMode, kArpUp}, {ArpRate, 3}, {ArpOctaves, 2}, {ArpGate, 55}, {ArpSwing, 22}, {ArpHold, 1},
    {Cutoff, 50}, {Resonance, 62}, {FilterEnvAmt, 40}, {FEnvDecay, 55}, {FEnvSustain, 0},
    {AEnvDecay, 72}, {AEnvSustain, 0}, {AEnvRelease, 40}, {Osc2Semi, 7}, {Osc2Detune, 30},
    {Lfo2Rate, 30}, {Mod1Src, kSrcLfo2}, {Mod1Dst, kDstCutoff}, {Mod1Amt, 18},
    {Mod2Src, kSrcRandom}, {Mod2Dst, kDstPan}, {Mod2Amt, 40}, {Volume, 124},
};

PRESET(kSplitPersonality){
    {FilterRoute, kRouteSplit}, {Osc2Shape, 127}, {Osc2Pw, 50}, {Osc2Semi, 12}, {Osc2Detune, 25},
    {Cutoff, 58}, {Resonance, 55}, {FilterEnvAmt, 30}, {FEnvDecay, 70}, {FEnvSustain, 30},
    {Filter2Mode, kF2HP}, {Cutoff2, 30}, {Resonance2, 70}, {Lfo2Rate, 55}, {Lfo2Shape, kLfoSine},
    {Mod1Src, kSrcLfo2}, {Mod1Dst, kDstCutoff2}, {Mod1Amt, 30}, {AEnvSustain, 110}, {AEnvRelease, 60},
    {Volume, 122},
};

PRESET(kVowelMorph){
    {FilterRoute, kRouteParallel}, {FilterMode, kBP}, {Filter2Mode, kF2BP}, {Cutoff, 68}, {Resonance, 100},
    {Cutoff2, 24}, {Resonance2, 100}, {FilterEnvAmt, 0}, {KeyTrack, 16}, {NoiseLevel, 25},
    {Lfo2Rate, 48}, {Lfo2Shape, kLfoTri}, {Mod1Src, kSrcLfo2}, {Mod1Dst, kDstCutoff}, {Mod1Amt, 14},
    {Mod2Src, kSrcLfo2}, {Mod2Dst, kDstCutoff2}, {Mod2Amt, -22}, {AEnvAttack, 50}, {AEnvSustain, 120},
    {AEnvRelease, 70}, {Volume, 118},
};

PRESET(kPressurePad){
    {ChorusMix, 50},
    {Unison, 2}, {UnisonDetune, 45}, {Osc1Shape, 72}, {Osc2Shape, 40}, {Osc2Semi, 12}, {Cutoff, 68},
    {Resonance, 35}, {FilterEnvAmt, 10}, {Mod1Src, kSrcAftertouch}, {Mod1Dst, kDstCutoff}, {Mod1Amt, 40},
    {Mod2Src, kSrcLfo2}, {Mod2Dst, kDstShape1}, {Mod2Amt, 24}, {Mod3Src, kSrcModWheel}, {Mod3Dst, kDstDrive},
    {Mod3Amt, 50}, {Lfo2Rate, 40}, {LfoSync, 0}, {AEnvAttack, 85}, {AEnvSustain, 115}, {AEnvRelease, 95},
    {PanSpread, 127}, {Volume, 124},
};

// ---- Added in 0.7: basses ----

PRESET(kReese){
    {VoiceMode, kLegato}, {Glide, 15}, {Osc2Detune, 70}, {Unison, 2}, {UnisonDetune, 40}, {SubLevel, 50},
    {Cutoff, 55}, {Resonance, 25}, {FilterEnvAmt, 10}, {Drive, 50}, {Lfo2Rate, 25},
    {Mod1Src, kSrcLfo2}, {Mod1Dst, kDstCutoff}, {Mod1Amt, 10}, {AEnvSustain, 127}, {AEnvRelease, 35},
    {Volume, 104},
};

PRESET(kFmBass){
    {VoiceMode, kMono}, {Osc1Shape, 0}, {Osc2Shape, 0}, {OscBalance, 63}, {Osc2Fm, 35},
    {Mod1Src, kSrcFEnv}, {Mod1Dst, kDstFm}, {Mod1Amt, 45}, {FEnvDecay, 60}, {FEnvSustain, 0},
    {FilterEnvAmt, 0}, {Cutoff, 100}, {Resonance, 0}, {SubLevel, 60}, {SubShape, 1},
    {AEnvDecay, 80}, {AEnvSustain, 100}, {AEnvRelease, 25}, {Drive, 25}, {Volume, 110},
};

PRESET(kPulseBass){
    {VoiceMode, kMono}, {Osc1Shape, 127}, {Osc1Pw, 40}, {Osc2Shape, 127}, {Osc2Semi, -12}, {OscBalance, -20},
    {LfoPw, 30}, {LfoRate, 50}, {LfoSync, 0}, {FilterMode, kLP12}, {Cutoff, 45}, {Resonance, 45},
    {FilterEnvAmt, 45}, {FEnvDecay, 62}, {FEnvSustain, 15}, {AEnvSustain, 110}, {AEnvRelease, 25},
    {Volume, 108},
};

PRESET(kRubberBass){
    {VoiceMode, kLegato}, {Glide, 30}, {Osc1Shape, 32}, {Osc2Semi, 12}, {OscBalance, -40},
    {Cutoff, 50}, {Resonance, 60}, {FilterEnvAmt, 40}, {FEnvDecay, 66}, {FEnvSustain, 10},
    {KeyTrack, 50}, {SubLevel, 70}, {SubShape, 1}, {Drive, 20}, {AEnvSustain, 115}, {AEnvRelease, 30},
    {Volume, 112},
};

PRESET(kBeatWobble){
    {VoiceMode, kMono}, {SubLevel, 90}, {Osc2Detune, 25}, {Cutoff, 40}, {Resonance, 80}, {Drive, 60},
    {FilterEnvAmt, 0}, {LfoShape, kLfoSine}, {LfoSync, kLfoBeat}, {LfoDiv, 10}, {LfoCutoff, 50},
    {AEnvSustain, 127}, {AEnvRelease, 30}, {Volume, 104},
};

// ---- keys ----

PRESET(kElectricSpore){
    {ChorusMix, 50},
    {Osc1Shape, 0}, {Osc2Shape, 0}, {OscBalance, 63}, {Osc2Fm, 20},
    {Mod1Src, kSrcAEnv}, {Mod1Dst, kDstFm}, {Mod1Amt, 35}, {Mod2Src, kSrcVelocity}, {Mod2Dst, kDstFm}, {Mod2Amt, 30},
    {Mod3Src, kSrcLfo2}, {Mod3Dst, kDstPan}, {Mod3Amt, 30}, {Lfo2Rate, 60}, {Lfo2Shape, kLfoSine},
    {Cutoff, 110}, {Resonance, 0}, {FilterEnvAmt, 0}, {KeyTrack, 0},
    {AEnvDecay, 100}, {AEnvSustain, 30}, {AEnvRelease, 70}, {VelAmp, 100}, {Volume, 112},
};

PRESET(kClavFever){
    {Osc1Shape, 127}, {Osc1Pw, 100}, {OscBalance, -64}, {FilterMode, kLP12}, {Cutoff, 70}, {Resonance, 30},
    {FilterEnvAmt, 40}, {FEnvDecay, 62}, {FEnvSustain, 20}, {VelFilter, 40}, {KeyTrack, 50},
    {AEnvDecay, 80}, {AEnvSustain, 40}, {AEnvRelease, 30}, {Drive, 30}, {VelAmp, 90}, {Volume, 112},
};

PRESET(kHostChords){
    {ChorusMix, 45}, {DelayMix, 20}, {DelayTime, 4},
    {Osc2Detune, 35}, {Cutoff, 58}, {Resonance, 35}, {FilterEnvAmt, 35}, {FEnvDecay, 80}, {FEnvSustain, 40},
    {AEnvAttack, 5}, {AEnvDecay, 90}, {AEnvSustain, 100}, {AEnvRelease, 70}, {PanSpread, 90}, {Volume, 100},
};

// ---- plucks ----

PRESET(kSyncPluck){
    {DelayMix, 25}, {DelayTime, 2}, {DelayFeedback, 40},
    {Osc2Sync, 1}, {OscBalance, 40}, {Mod1Src, kSrcFEnv}, {Mod1Dst, kDstOsc2Pitch}, {Mod1Amt, 45},
    {Cutoff, 70}, {Resonance, 20}, {FilterEnvAmt, 30}, {FEnvDecay, 62}, {FEnvSustain, 0},
    {AEnvDecay, 82}, {AEnvSustain, 0}, {AEnvRelease, 55}, {PanSpread, 70}, {Volume, 116},
};

PRESET(kKalimba){
    {DelayMix, 25}, {DelayTime, 5}, {DelayFeedback, 35},
    {Osc1Shape, 0}, {Osc1Semi, 19}, {Osc2Shape, 0}, {OscBalance, 63},
    {Mod1Src, kSrcFEnv}, {Mod1Dst, kDstFm}, {Mod1Amt, 50}, {FEnvDecay, 50}, {FEnvSustain, 0},
    {FilterEnvAmt, 0}, {Cutoff, 115}, {Resonance, 0}, {KeyTrack, 0},
    {AEnvDecay, 92}, {AEnvSustain, 0}, {AEnvRelease, 80}, {VelAmp, 90}, {PanSpread, 60}, {Volume, 118},
};

PRESET(kNeonPluck){
    {ChorusMix, 30}, {DelayMix, 40}, {DelayTime, 3}, {DelayFeedback, 55},
    {Unison, 2}, {UnisonDetune, 30}, {Cutoff, 48}, {Resonance, 70}, {FilterEnvAmt, 55}, {FEnvDecay, 70},
    {FEnvSustain, 0}, {AEnvDecay, 85}, {AEnvSustain, 0}, {AEnvRelease, 50}, {PanSpread, 100}, {Volume, 124},
};

// ---- leads ----

PRESET(kFeverLead){
    {ChorusMix, 25}, {DelayMix, 30}, {DelayTime, 3}, {DelayFeedback, 40},
    {VoiceMode, kLegato}, {Glide, 22}, {Unison, 3}, {UnisonDetune, 45}, {Osc2Semi, 12}, {Osc2Detune, 25},
    {Cutoff, 88}, {Resonance, 25}, {FilterEnvAmt, 20}, {LfoPitch, 18}, {LfoRate, 88}, {LfoSync, 0},
    {Mod1Src, kSrcModWheel}, {Mod1Dst, kDstCutoff}, {Mod1Amt, 30}, {AEnvRelease, 50}, {PanSpread, 100},
    {Volume, 114},
};

PRESET(kWhistle){
    {DelayMix, 30}, {DelayTime, 4}, {DelayFeedback, 40},
    {VoiceMode, kLegato}, {Glide, 35}, {Osc1Shape, 0}, {OscBalance, -64}, {NoiseLevel, 12},
    {Cutoff, 100}, {Resonance, 0}, {FilterEnvAmt, 0}, {LfoPitch, 16}, {LfoRate, 90}, {LfoSync, 0},
    {AEnvAttack, 50}, {AEnvSustain, 120}, {AEnvRelease, 60}, {Volume, 124},
};

PRESET(kToxicLead){
    {DelayMix, 25}, {DelayTime, 2}, {DelayFeedback, 35},
    {VoiceMode, kLegato}, {Glide, 12}, {Osc1Shape, 127}, {Osc2Semi, 7}, {Osc2Fm, 30}, {Drive, 90},
    {FilterMode, kLP12}, {Cutoff, 80}, {Resonance, 45}, {FilterEnvAmt, 20},
    {AEnvSustain, 115}, {AEnvRelease, 45}, {Volume, 108},
};

PRESET(kMutagenLead){
    {VoiceMode, kMono}, {Glide, 10}, {Osc2Shape, 127}, {Osc2Semi, -12}, {Cutoff, 60}, {Resonance, 50},
    {FilterEnvAmt, 15}, {LfoRate, 88}, {LfoSync, 0},
    {Mod1Src, kSrcModWheel}, {Mod1Dst, kDstCutoff}, {Mod1Amt, 50},
    {Mod2Src, kSrcLfo1}, {Mod2Dst, kDstPitch}, {Mod2Amt, 8},
    {Mod3Src, kSrcAftertouch}, {Mod3Dst, kDstCutoff}, {Mod3Amt, 30},
    {AEnvSustain, 120}, {AEnvRelease, 40}, {Volume, 112},
};

// ---- pads ----

PRESET(kSlowBloom){
    {ChorusMix, 60}, {DelayMix, 35}, {DelayTime, 5}, {DelayFeedback, 60},
    {Osc2Shape, 110}, {Unison, 2}, {UnisonDetune, 35}, {Cutoff, 30}, {Resonance, 30}, {FilterEnvAmt, 50},
    {FEnvAttack, 110}, {FEnvDecay, 110}, {FEnvSustain, 80}, {FEnvRelease, 110},
    {AEnvAttack, 80}, {AEnvSustain, 120}, {AEnvRelease, 105}, {PanSpread, 127}, {Volume, 100},
};

PRESET(kGlassPad){
    {ChorusMix, 70}, {DelayMix, 40}, {DelayTime, 6}, {DelayFeedback, 65}, {DelayTone, 50},
    {Osc1Shape, 0}, {Osc2Shape, 32}, {Osc2Semi, 12}, {Osc2Fm, 15}, {Lfo2Rate, 30},
    {Mod1Src, kSrcLfo2}, {Mod1Dst, kDstFm}, {Mod1Amt, 25}, {Cutoff, 105}, {Resonance, 10}, {FilterEnvAmt, 0},
    {AEnvAttack, 90}, {AEnvSustain, 115}, {AEnvRelease, 105}, {PanSpread, 127}, {Volume, 104},
};

PRESET(kQuarantine){
    {ChorusMix, 40}, {DelayMix, 30}, {DelayTime, 3}, {DelayFeedback, 45},
    {Osc2Detune, 40}, {Cutoff, 70}, {Resonance, 30}, {FilterEnvAmt, 0},
    {Lfo2Shape, kLfoSquare}, {Lfo2Sync, kLfoBeat}, {Lfo2Div, 12},
    {Mod1Src, kSrcLfo2}, {Mod1Dst, kDstAmp}, {Mod1Amt, 60},
    {AEnvAttack, 60}, {AEnvSustain, 120}, {AEnvRelease, 80}, {PanSpread, 110}, {Volume, 92},
};

PRESET(kSporeCloud){
    {ChorusMix, 40}, {DelayMix, 45}, {DelayTime, 6}, {DelayFeedback, 60},
    {Osc1Shape, 32}, {Osc2Shape, 32}, {NoiseLevel, 127}, {Drive, 30}, {FilterMode, kBP}, {Cutoff, 82}, {Resonance, 70},
    {FilterEnvAmt, 0}, {Mod1Src, kSrcRandom}, {Mod1Dst, kDstCutoff}, {Mod1Amt, 25},
    {Mod2Src, kSrcRandom}, {Mod2Dst, kDstPan}, {Mod2Amt, 60}, {LfoCutoff, 20}, {LfoRate, 30}, {LfoSync, 0},
    {AEnvAttack, 95}, {AEnvSustain, 120}, {AEnvRelease, 110}, {Volume, 127},
};

PRESET(kIncubator){
    {ChorusMix, 50},
    {Osc2Shape, 127}, {Osc2Detune, 30}, {Unison, 2}, {UnisonDetune, 40},
    {LfoPw, 40}, {LfoRate, 40}, {LfoSync, 0}, {Cutoff, 80}, {Resonance, 15}, {FilterEnvAmt, 10},
    {AEnvAttack, 75}, {AEnvSustain, 115}, {AEnvRelease, 95}, {PanSpread, 127}, {Volume, 100},
};

// ---- drums: play them on any key; pitch follows the key ----

PRESET(kViralKick){
    {Osc1Shape, 0}, {Osc1Semi, -12}, {OscBalance, -64}, {Mod1Src, kSrcFEnv}, {Mod1Dst, kDstPitch}, {Mod1Amt, 56},
    {FEnvDecay, 48}, {FEnvSustain, 0}, {FilterEnvAmt, 0}, {Cutoff, 127}, {Resonance, 0}, {KeyTrack, 0},
    {AEnvDecay, 78}, {AEnvSustain, 0}, {AEnvRelease, 60}, {Drive, 35}, {VelAmp, 90}, {Volume, 120},
};

PRESET(kSnareCell){
    {Osc1Shape, 32}, {OscBalance, -64}, {NoiseLevel, 120}, {Mod1Src, kSrcFEnv}, {Mod1Dst, kDstPitch},
    {Mod1Amt, 30}, {FEnvDecay, 45}, {FEnvSustain, 0}, {FilterEnvAmt, 0}, {Cutoff, 106}, {Resonance, 0},
    {KeyTrack, 0}, {Drive, 40}, {AEnvDecay, 74}, {AEnvSustain, 0}, {AEnvRelease, 55}, {VelAmp, 90},
    {Volume, 127},
};

PRESET(kHatCulture){
    {Osc1Shape, 127}, {Osc1Semi, 24}, {Osc2Shape, 127}, {Osc2Semi, 24}, {Osc2Detune, 110}, {Osc2Fm, 100},
    {NoiseLevel, 60}, {Drive, 60}, {FilterMode, kHP}, {Cutoff, 104}, {Resonance, 20}, {FilterEnvAmt, 0},
    {KeyTrack, 0}, {AEnvDecay, 64}, {AEnvSustain, 0}, {AEnvRelease, 45}, {VelAmp, 100}, {PanSpread, 0},
    {Volume, 127},
};

PRESET(kTomPox){
    {DelayMix, 15}, {DelayTime, 2}, {DelayFeedback, 25},
    {Osc1Shape, 0}, {OscBalance, -64}, {NoiseLevel, 15}, {Mod1Src, kSrcFEnv}, {Mod1Dst, kDstPitch},
    {Mod1Amt, 40}, {FEnvDecay, 60}, {FEnvSustain, 0}, {FilterEnvAmt, 0}, {Cutoff, 110}, {Resonance, 0},
    {AEnvDecay, 88}, {AEnvSustain, 0}, {AEnvRelease, 70}, {Drive, 20}, {VelAmp, 90}, {Volume, 120},
};

// ---- effects ----

PRESET(kOutbreakRiser){
    {DelayMix, 35}, {DelayTime, 3}, {DelayFeedback, 55},
    {Unison, 3}, {UnisonDetune, 70}, {NoiseLevel, 60}, {Cutoff, 20}, {Resonance, 50}, {FilterEnvAmt, 63},
    {FEnvAttack, 120}, {FEnvSustain, 127}, {FEnvRelease, 90},
    {Mod1Src, kSrcFEnv}, {Mod1Dst, kDstPitch}, {Mod1Amt, 45},
    {AEnvAttack, 100}, {AEnvSustain, 127}, {AEnvRelease, 100}, {PanSpread, 127}, {Volume, 110},
};

PRESET(kSiren){
    {DelayMix, 25}, {DelayTime, 4}, {DelayFeedback, 45},
    {VoiceMode, kLegato}, {Osc1Shape, 127}, {Osc2Shape, 127}, {Osc2Detune, 30}, {LfoShape, kLfoTri},
    {LfoSync, 0}, {LfoRate, 55}, {LfoPitch, 127}, {Cutoff, 90}, {Resonance, 20}, {FilterEnvAmt, 0},
    {AEnvSustain, 120}, {AEnvRelease, 60}, {Volume, 96},
};

PRESET(kSampleHold){
    {DelayMix, 35}, {DelayTime, 3}, {DelayFeedback, 50},
    {LfoShape, kLfoSampleHold}, {LfoSync, kLfoBeat}, {LfoDiv, 12}, {LfoCutoff, 40},
    {Cutoff, 60}, {Resonance, 95}, {FilterEnvAmt, 0}, {Drive, 30},
    {AEnvSustain, 120}, {AEnvRelease, 50}, {PanSpread, 80}, {Volume, 92},
};

// ---- spectral waves (1.0): one per family, each moving Shape a different way ----

PRESET(kFormantChoir){ // Formant: LFO 2 breathes between vowel and saw
    {ChorusMix, 60}, {DelayMix, 30}, {DelayTime, 6}, {DelayFeedback, 60}, {DelayTone, 55},
    {Osc1Wave, 6}, {Osc2Wave, 7}, {Osc1Shape, 0}, {Osc2Shape, 10}, {Osc2Detune, 45},
    {Unison, 2}, {UnisonDetune, 35}, {NoiseLevel, 15},
    {Lfo2Rate, 30}, {Mod1Src, kSrcLfo2}, {Mod1Dst, kDstShape1}, {Mod1Amt, 20},
    {Mod2Src, kSrcRandom}, {Mod2Dst, kDstShape2}, {Mod2Amt, 15},
    {Cutoff, 88}, {Resonance, 10}, {FilterEnvAmt, 0},
    {AEnvAttack, 85}, {AEnvSustain, 120}, {AEnvRelease, 100}, {PanSpread, 127}, {Volume, 100},
};

PRESET(kTonewheelFever){ // Organ: mod wheel pulls in the bright registration
    {ChorusMix, 45}, {ChorusRate, 70}, {ChorusDepth, 50},
    {Osc1Wave, 9}, {Osc2Wave, 12}, {Osc1Shape, 0}, {Osc2Shape, 0}, {Osc2Semi, 12}, {Osc2Detune, 5},
    {OscBalance, -30}, {Mod1Src, kSrcModWheel}, {Mod1Dst, kDstBalance}, {Mod1Amt, 50},
    {Cutoff, 127}, {Resonance, 0}, {FilterEnvAmt, 0}, {Drive, 25},
    {AEnvAttack, 5}, {AEnvDecay, 0}, {AEnvSustain, 127}, {AEnvRelease, 18}, {VelAmp, 0},
    {LfoPitch, 5}, {LfoRate, 90}, {Volume, 90},
};

PRESET(kCrystalColony){ // Sparse: harder hits turn the glass toward saw
    {DelayMix, 40}, {DelayTime, 5}, {DelayFeedback, 55},
    {Osc1Wave, 15}, {Osc2Wave, 16}, {Osc1Shape, 0}, {Osc2Shape, 0}, {Osc2Semi, 12}, {Osc2Detune, 10},
    {Osc2Fm, 10}, {Mod1Src, kSrcVelocity}, {Mod1Dst, kDstShape1}, {Mod1Amt, 24},
    {Cutoff, 112}, {Resonance, 0}, {FilterEnvAmt, 15}, {FEnvDecay, 70}, {FEnvSustain, 0}, {KeyTrack, 40},
    {AEnvDecay, 100}, {AEnvSustain, 0}, {AEnvRelease, 95}, {VelAmp, 90}, {PanSpread, 90}, {Volume, 112},
};

PRESET(kCombCrawler){ // Comb: the filter envelope opens the comb into a saw
    {VoiceMode, kMono}, {Glide, 15}, {Osc1Wave, 17}, {Osc1Shape, 0}, {OscBalance, -64}, {SubLevel, 70},
    {Mod1Src, kSrcFEnv}, {Mod1Dst, kDstShape1}, {Mod1Amt, 40},
    {Cutoff, 48}, {Resonance, 45}, {FilterEnvAmt, 38}, {FEnvDecay, 58}, {FEnvSustain, 10},
    {AEnvSustain, 115}, {AEnvRelease, 25}, {Drive, 45}, {Volume, 112},
};

PRESET(kHarmonicTide){ // Peak: LFO 2 rolls the boosted harmonic in and out
    {ChorusMix, 25}, {DelayMix, 30}, {DelayTime, 4}, {DelayFeedback, 45},
    {VoiceMode, kLegato}, {Glide, 20},
    {Osc1Wave, 23}, {Osc2Wave, 24}, {Osc1Shape, 30}, {Osc2Shape, 30}, {Osc2Detune, 35},
    {Lfo2Rate, 35}, {Mod1Src, kSrcLfo2}, {Mod1Dst, kDstShape1}, {Mod1Amt, 30},
    {Mod2Src, kSrcLfo2}, {Mod2Dst, kDstShape2}, {Mod2Amt, -30},
    {Cutoff, 100}, {Resonance, 20}, {FilterEnvAmt, 10}, {LfoPitch, 8}, {LfoRate, 80},
    {AEnvSustain, 120}, {AEnvRelease, 60}, {Volume, 104},
};

PRESET(kHiveLead){ // Buzz: bright unison; the mod wheel darkens it
    {DelayMix, 30}, {DelayTime, 2}, {DelayFeedback, 40},
    {VoiceMode, kLegato}, {Glide, 18}, {Unison, 3}, {UnisonDetune, 45},
    {Osc1Wave, 25}, {Osc2Wave, 26}, {Osc1Shape, 0}, {Osc2Shape, 0}, {Osc2Semi, 12}, {Osc2Detune, 30},
    {Mod1Src, kSrcModWheel}, {Mod1Dst, kDstCutoff}, {Mod1Amt, -25},
    {Cutoff, 92}, {Resonance, 25}, {FilterEnvAmt, 20}, {Drive, 50},
    {AEnvSustain, 120}, {AEnvRelease, 45}, {Volume, 105},
};

PRESET(kSporeDrift){ // Spore: every note blends its waves differently
    {ChorusMix, 40}, {DelayMix, 45}, {DelayTime, 6}, {DelayFeedback, 65},
    {Osc1Wave, 29}, {Osc2Wave, 31}, {Osc1Shape, 8}, {Osc2Shape, 8}, {Osc2Semi, 7}, {Osc2Detune, 30},
    {Mod1Src, kSrcRandom}, {Mod1Dst, kDstShape1}, {Mod1Amt, 40},
    {Mod2Src, kSrcRandom}, {Mod2Dst, kDstShape2}, {Mod2Amt, 40},
    {Mod3Src, kSrcLfo2}, {Mod3Dst, kDstPan}, {Mod3Amt, 40},
    {Cutoff, 84}, {Resonance, 15}, {FilterEnvAmt, 10}, {FEnvAttack, 90},
    {AEnvAttack, 90}, {AEnvSustain, 120}, {AEnvRelease, 110}, {PanSpread, 120}, {Volume, 100},
};

PRESET(kHollowReed){ // Hollow: breathy reed; pressure opens it toward saw
    {DelayMix, 25}, {DelayTime, 2}, {DelayFeedback, 30},
    {VoiceMode, kLegato}, {Glide, 10},
    {Osc1Wave, 2}, {Osc2Wave, 3}, {Osc1Shape, 0}, {Osc2Shape, 0}, {Osc2Semi, 12}, {OscBalance, -30},
    {NoiseLevel, 25}, {Mod1Src, kSrcAftertouch}, {Mod1Dst, kDstShape1}, {Mod1Amt, 30},
    {Cutoff, 80}, {Resonance, 15}, {FilterEnvAmt, 25}, {FEnvAttack, 40}, {FEnvDecay, 80}, {FEnvSustain, 60},
    {AEnvAttack, 35}, {AEnvSustain, 120}, {AEnvRelease, 40}, {LfoPitch, 8}, {LfoRate, 78}, {Volume, 110},
};

#undef PRESET

} // namespace

const char* const kOptPresetNames[PATHOGEN_NUM_PRESETS] = {
    "Init",         "Classic Brass", "Acid Infection", "Sync Scream", "Virulent Pad",  "Sub Bass",
    "Glass Bell",   "Hollow Pluck",  "Mutant Stab",    "Wobble Germ", "Wind Choir",    "Square Lead",
    "PWM Strings",  "Ring Fever",    "Drawbar Organ",  "Dark Drone",  "Swarm Lead",    "Contagion Arp",
    "Split Persona", "Vowel Morph",  "Pressure Pad",
    // Added in 0.7: always append, never insert (Infect Strain stores the index).
    "Reese Strain", "FM Bacillus",   "Pulse Bass",     "Rubber Bass", "Beat Wobble",
    "Electric Spore", "Clav Fever",  "Host Chords",
    "Sync Pluck",   "Kalimba Germ",  "Neon Pluck",
    "Fever Lead",   "Whistle Virus", "Toxic Lead",     "Mutagen Lead",
    "Slow Bloom",   "Glass Pad",     "Quarantine",     "Spore Cloud", "Incubator",
    "Viral Kick",   "Snare Cell",    "Hat Culture",    "Tom Pox",
    "Outbreak Riser", "Siren Germ",  "S&H Mutation",
    // Added in 1.0 (spectral waves)
    "Formant Choir", "Tonewheel Fever", "Crystal Colony", "Comb Crawler",
    "Harmonic Tide", "Hive Lead",     "Spore Drift",    "Hollow Reed",
};

#define ENTRY(i, var) {kOptPresetNames[i], var, COUNT(var)}
const Preset kPresets[] = {
    ENTRY(0, kInit),          ENTRY(1, kBrass),        ENTRY(2, kAcid),
    ENTRY(3, kSyncScream),    ENTRY(4, kPad),          ENTRY(5, kSubBass),
    ENTRY(6, kGlassBell),     ENTRY(7, kHollowPluck),  ENTRY(8, kMutantStab),
    ENTRY(9, kWobble),        ENTRY(10, kWindChoir),   ENTRY(11, kSquareLead),
    ENTRY(12, kPwmStrings),   ENTRY(13, kRingFever),   ENTRY(14, kOrgan),
    ENTRY(15, kDarkDrone),    ENTRY(16, kSwarm),       ENTRY(17, kContagionArp),
    ENTRY(18, kSplitPersonality), ENTRY(19, kVowelMorph), ENTRY(20, kPressurePad),
    ENTRY(21, kReese),        ENTRY(22, kFmBass),      ENTRY(23, kPulseBass),
    ENTRY(24, kRubberBass),   ENTRY(25, kBeatWobble),  ENTRY(26, kElectricSpore),
    ENTRY(27, kClavFever),    ENTRY(28, kHostChords),  ENTRY(29, kSyncPluck),
    ENTRY(30, kKalimba),      ENTRY(31, kNeonPluck),   ENTRY(32, kFeverLead),
    ENTRY(33, kWhistle),      ENTRY(34, kToxicLead),   ENTRY(35, kMutagenLead),
    ENTRY(36, kSlowBloom),    ENTRY(37, kGlassPad),    ENTRY(38, kQuarantine),
    ENTRY(39, kSporeCloud),   ENTRY(40, kIncubator),   ENTRY(41, kViralKick),
    ENTRY(42, kSnareCell),    ENTRY(43, kHatCulture),  ENTRY(44, kTomPox),
    ENTRY(45, kOutbreakRiser), ENTRY(46, kSiren),      ENTRY(47, kSampleHold),
    ENTRY(48, kFormantChoir), ENTRY(49, kTonewheelFever), ENTRY(50, kCrystalColony),
    ENTRY(51, kCombCrawler),  ENTRY(52, kHarmonicTide), ENTRY(53, kHiveLead),
    ENTRY(54, kSporeDrift),   ENTRY(55, kHollowReed),
};
#undef ENTRY
static_assert(sizeof(kPresets) / sizeof(kPresets[0]) == PATHOGEN_NUM_PRESETS, "update PATHOGEN_NUM_PRESETS");
#undef COUNT

const int kNumPresets = (int)(sizeof(kPresets) / sizeof(kPresets[0]));

// ASCII case-insensitive comparison (strcasecmp is POSIX-only).
static bool sameName(const char* a, const char* b) {
    auto lower = [](char c) { return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c; };
    for (; *a && *b; ++a, ++b)
        if (lower(*a) != lower(*b)) return false;
    return *a == *b;
}

int findPreset(const char* name) {
    if (!name) return -1;
    for (int i = 0; i < kNumPresets; ++i)
        if (sameName(kPresets[i].name, name)) return i;
    return -1;
}

void presetValues(int index, int* out) {
    for (int i = 0; i < kNumParams; ++i) out[i] = kParamInfo[i].def;
    if (index < 0 || index >= kNumPresets) return;
    const Preset& p = kPresets[index];
    for (int i = 0; i < p.count; ++i) out[p.values[i].id] = clampParam(p.values[i].id, p.values[i].value);
}

void applyPreset(Engine& engine, int index) {
    int v[kNumParams];
    presetValues(index, v);
    for (int i = 0; i < kNumParams; ++i)
        if (i != StrainSource) engine.setParam(i, v[i]); // a captured strain outlives preset changes
}

} // namespace pathogen
