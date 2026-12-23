#pragma once

#include <array>
#include <optional>
#include <string_view>

#include "haylen/core/Json.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics {

// The options of a texture asset as the asset requests and the files of the app write them, such as `{"filter": "linear", "wrap": "repeat"}`, which every asset that makes textures takes.
class TextureAssetOptions final {
  public:
    static constexpr std::array<std::string_view, 14> kKeys{"filter", "minFilter", "mipFilter", "wrap", "wrapU", "wrapV", "wrapW", "mipmaps", "anisotropy", "lodBias", "minLod", "maxLod", "borderColor", "colorSpace"};

    // Throws `std::invalid_argument` with `Unknown option "<key>".` for a key that is not an option of a texture and with a sentence that names the option for a value it does not take.
    [[nodiscard]] static Texture::Options read(const core::Json& options);
    [[nodiscard]] static core::Json write(Texture::Options options);

    // The option `anisotropy` of an asset that makes textures, or nothing without one. Throws `std::invalid_argument` for a value that is no whole number.
    [[nodiscard]] static std::optional<int> readAnisotropy(const core::Json& options);

    // Throws `std::invalid_argument` for samples of anisotropic filtering outside 1 to `most`, those that the device takes.
    static void checkAnisotropy(int anisotropy, int most);

    // The options of a texture among the options of another asset, such as a grid font that makes the texture of its page.
    [[nodiscard]] static core::Json pick(const core::Json& options);

  private:
    [[nodiscard]] static std::optional<Texture::Filter> readFilter(const core::Json& options, const char* key);
    [[nodiscard]] static Texture::Wrap readWrap(const core::Json& value, const char* key);
    [[nodiscard]] static float readLevel(const core::Json& options, const char* key, float fallback);
};

} // namespace haylen::graphics
