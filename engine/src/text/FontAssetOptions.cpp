#include "haylen/text/FontAssetOptions.hpp"

#include <algorithm>
#include <stdexcept>
#include <string>

#include "haylen/core/JsonNumber.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/SimilarName.hpp"

namespace haylen::text {

// The values convert only once they fit their types, since a number past the range of its type has no conversion.
TrueTypeFont::Options FontAssetOptions::read(const core::Json& options) {
    const core::JsonReader reader = core::JsonReader::fromSubject(options, "options of a font");
    reader.requireObject();
    for (const auto& [key, value] : options.items()) {
        if (std::ranges::find(kKeys, key) == kKeys.end()) {
            throw std::invalid_argument("Unknown option \"" + key + "\"." + core::SimilarName::ask(key, kKeys));
        }
    }

    TrueTypeFont::Options result;
    reader.readInto("bakeSize", result.bakeSize);
    reader.readInto("spread", result.spread);
    reader.readInto("atlasSize", result.atlasSize);
    reader.readInto("face", result.face);
    return result;
}

core::Json FontAssetOptions::write(const TrueTypeFont::Options& options) {
    return {{"bakeSize", core::JsonNumber::fromFloat(options.bakeSize)}, {"spread", options.spread}, {"atlasSize", options.atlasSize}, {"face", options.face}};
}

} // namespace haylen::text
