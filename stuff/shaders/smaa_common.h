// optech2: shared setup for the SMAA passes (SMAA by Jorge Jimenez et al., MIT licence, LICENSE-SMAA.txt).
// SMAA_RT_METRICS is (1 / width, 1 / height, width, height) of the image being smoothed.
#define SMAA_GLSL_4 1
#define SMAA_PRESET_HIGH 1
#define SMAA_AREATEX_SELECT(sample) sample.rg
#define SMAA_SEARCHTEX_SELECT(sample) sample.r
