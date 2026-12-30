#pragma once

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The entry of the plugin `c-hyphens`, a plugin of the engine written in C11 that hyphenates words through the contract alone: a word may split with a hyphen after every vowel that a consonant and a vowel follow, as the syllables of many languages do.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_hyphens(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
