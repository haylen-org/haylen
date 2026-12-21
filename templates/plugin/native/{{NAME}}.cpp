#include "{{NAME}}Plugin.hpp"

#include "haylen/contract/HaylenContract.h"

// The init function that `native.load('{{ID}}', {init = '{{SYMBOL}}_haylen_init'})` finds by its C name, which forwards to the plugin.
extern "C" HAYLEN_PLUGIN_EXPORT int {{SYMBOL}}_haylen_init(const HaylenNativeApi* api) {
    return {{SYMBOL}}::{{NAME}}Plugin::initialize(api);
}
