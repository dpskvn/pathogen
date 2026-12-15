#include "pathogen/Params.h"

#include <cstring>

namespace pathogen {

// Option labels are drawn in a ~16px cell on the Move, so keep them to 3-4 chars.
static const char* const kOptOffOn[]     = {"Off", "On"};
static const char* const kOptSubShape[]  = {"Sqr", "Tri"};
static const char* const kOptFiltMode[]  = {"LP24", "LP12", "BP", "HP"};
static const char* const kOptLfoShape[]  = {"Sin", "Tri", "Saw", "Sqr", "S&H"};
static const char* const kOptLfoSync[]   = {"Free", "Key"};
static const char* const kOptVoiceMode[] = {"Poly", "Mono", "Leg"};
static const char* const kOptRoute[]     = {"Off", "Ser", "Par", "Splt"};
static const char* const kOptFilt2Mode[] = {"LP", "HP", "BP", "Ntch"};
static const char* const kOptModSrc[]    = {"Off", "LFO1", "LFO2", "FEnv", "AEnv", "Velo", "Key", "ModW", "AT", "Rand"};
static const char* const kOptModDst[]    = {"Off", "Ptch", "Osc2", "Shp1", "Shp2", "PW",   "FM",  "Bal",
                                            "Cut", "Res",  "Cut2", "Drv",  "Nois", "Amp", "Pan", "LRt1"};
static const char* const kOptArpMode[]   = {"Off", "Up", "Down", "UpDn", "Rand", "Ord"};
static const char* const kOptArpRate[]   = {"1/4", "1/8", "1/8T", "1/16", "16T", "1/32"};
static const char* const kOptDelayTime[] = {"1/16", "1/8T", "1/8", "1/8D", "1/4", "1/4D", "1/2"};

const ParamInfo kParamInfo[kNumParams] = {
#define PATHOGEN_X_INFO(id, key, name, shortName, mn, mx, df, kind, opts, unit) \
    {key, name, shortName, mn, mx, df, ParamKind::kind, opts, unit},
    PATHOGEN_PARAM_LIST(PATHOGEN_X_INFO)
#undef PATHOGEN_X_INFO
};

int findParam(const char* key) {
    for (int i = 0; i < kNumParams; ++i)
        if (std::strcmp(kParamInfo[i].key, key) == 0) return i;
    return -1;
}

} // namespace pathogen
