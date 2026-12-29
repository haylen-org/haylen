#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/debug/Window.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureDisplay.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::graphics {
class TextureResource;
}

namespace haylen::debug {

class DebugPlugin;

// The texture window of the debug tools: a list of every texture that lives on the GPU, those of the app, of its render targets and of the renderers, such as the shadow maps of 3D, and the picture of the chosen one with its size, its type, its format and its memory. The window shows any mip level, layer, face or slice, the channels alone and a range of values as black to white, and an image view that zooms, moves and reads the pixel under the pointer. The picture draws again in every frame that shows the window, so a render target shows as the last frame left it, and nothing of it stays on the GPU once the window is hidden.
class TexturesWindow final : public Window {
  public:
    static constexpr std::string_view kTitle = "Textures";
    static constexpr double kRefreshSeconds = 0.5;
    static constexpr math::Vec2 kSize{620.0F, 1000.0F};
    static constexpr float kViewHeight = 460.0F;

    // The name of the picture among the images of the UI, and the longest side of the picture in pixels.
    static constexpr std::string_view kPicture = "@haylen-texture-window";
    static constexpr int kPictureSide = 2048;

    TexturesWindow(core::Engine& appEngine, DebugPlugin& plugin) noexcept : engine(appEngine), debug(plugin) {}

    [[nodiscard]] std::string_view getTitle() const override {
        return kTitle;
    }
    [[nodiscard]] bool isShown() const override;
    [[nodiscard]] math::Vec2 getSize() const override {
        return kSize;
    }

    [[nodiscard]] core::Json buildBody() override;
    void update(ui::Gui& gui, double seconds) override;
    void hear(ui::Gui& gui, const ui::NodeEvent& event) override;
    void close() override;

    // Chooses the texture that the window shows and how it shows it. Throws `std::invalid_argument` for a texture that the window does not list and for a display that the texture cannot take.
    void choose(const graphics::Texture& texture, const graphics::TextureDisplay& value);

    // Fills the list with the textures that the window lists, every one of the device besides views of other textures, frames of streams of the system and its own picture.
    void readTextures(std::vector<graphics::Texture>& textures) const;

    // Lets go of the picture, which the window makes again when it shows.
    void release();

  private:
    // A texture of the list, with the id of its item and the text that names it.
    struct Entry {
        std::uint32_t id = 0;
        std::string text;

        [[nodiscard]] bool operator==(const Entry&) const = default;
    };

    static constexpr std::string_view kHint = "Choose a texture to see what it holds.";

    // The channels that the window picks by the kind of the texture, as an item beside the names of `graphics::TextureDisplay::Channels`.
    static constexpr std::string_view kAutomatic = "automatic";
    static constexpr int kFaces = 6;

    // The least distance between the values that show black and white, and the same as a share of the larger one, which keeps two large values apart.
    static constexpr float kLeastRange = 0.0001F;
    static constexpr float kRangeShare = 0.00001F;

    [[nodiscard]] static std::string getName(const graphics::Texture& texture);
    [[nodiscard]] static std::string describe(const graphics::Texture& texture);
    [[nodiscard]] static core::Json makeField(std::string_view id, std::string_view text, core::Json field);
    [[nodiscard]] static core::Json makeChannels();
    [[nodiscard]] static core::Json makeFaces();
    [[nodiscard]] static float getRangeGap(float bound) noexcept;
    [[nodiscard]] static bool hasFaces(const graphics::Texture& texture) noexcept;

    // The pixels of the mip level that shows, along x and y.
    [[nodiscard]] math::Vec2 getLevelSize(const graphics::Texture& texture) const noexcept;

    void listTextures(ui::Gui& gui);
    void showControls(ui::Gui& gui, const graphics::Texture& texture);
    void showNothing(ui::Gui& gui);
    void draw(ui::Gui& gui, const graphics::Texture& texture);
    void pick(std::string_view id);
    void setNumber(std::string_view id, double value);

    core::Engine& engine;
    DebugPlugin& debug;

    // The window never keeps the chosen texture alive, so a texture that the app let go of leaves the window.
    std::weak_ptr<graphics::TextureResource> chosen;
    graphics::TextureDisplay display;
    graphics::RenderTarget picture;
    core::Connection pictureName;

    std::vector<graphics::Texture> living;
    std::vector<Entry> listed;
    std::vector<Entry> listing;
    std::string info;
    double elapsed = 0.0;
    bool controlsChanged = true;
    bool pictureShown = false;
};

} // namespace haylen::debug
