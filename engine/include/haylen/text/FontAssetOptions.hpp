#pragma once

#include "haylen/core/Json.hpp"
#include "haylen/text/TrueTypeFont.hpp"

namespace haylen::text {

// The options of a font asset as the asset requests write them, such as `{"bakeSize": 64, "face": 1}`.
class FontAssetOptions final {
  public:
    // Throws `std::invalid_argument` for an option that a font does not take and with a sentence that names the option for a value out of its range.
    [[nodiscard]] static TrueTypeFont::Options read(const core::Json& options);
    [[nodiscard]] static core::Json write(const TrueTypeFont::Options& options);

  private:
    [[nodiscard]] static float readSize(const core::Json& options, const char* key, float fallback);
    [[nodiscard]] static int readInteger(const core::Json& options, const char* key, int fallback);
};

} // namespace haylen::text
