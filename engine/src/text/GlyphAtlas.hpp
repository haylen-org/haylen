#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "haylen/core/JobSystem.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/TaskHandle.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Texture.hpp"
#include "text/DistanceField.hpp"
#include "text/FontFile.hpp"

namespace haylen::text {

class GlyphFields;

// The image that holds the distance fields of the glyphs of one font file, which packs them in shelves, grows as glyphs come and never moves one. A glyph takes its place at once, and the `GlyphFields` of the engine fill it before the frame that draws it reaches the GPU. An atlas without them builds every field itself as it syncs.
class GlyphAtlas final {
  public:
    // What the place of a glyph holds: nothing, the first picture that stands for its field, or the exact field.
    enum class Image : std::uint8_t {
        None,
        Picture,
        Exact,
    };

    // A glyph whose place does not hold its exact field yet, in the order the glyphs came, with the task that builds the field while the first picture shows.
    struct Waiting {
        std::uint32_t glyph = 0;
        DistanceField box{};
        graphics::Device::Region region{};
        Image image = Image::None;

        // Whether a draw of the frame shows the glyph, which its texture must hold before the atlas grows out of it.
        bool drawn = false;

        // Whether an image that lasts longer than its frame draws the glyph, so it takes the exact field at once.
        bool urgent = false;
        core::TaskHandle task{};
    };

    // The font shares the file with the tasks that read it, so a font that leaves while they run keeps the file alive and drops what they built.
    GlyphAtlas(graphics::Device& graphicsDevice, std::shared_ptr<const FontFile> fontFile, float pixelScale, int spreadPixels, int size, std::weak_ptr<GlyphFields> glyphFields);
    ~GlyphAtlas();

    GlyphAtlas(const GlyphAtlas&) = delete;
    GlyphAtlas& operator=(const GlyphAtlas&) = delete;

    // Gives a glyph its place, whose box `DistanceField::measure` returned. Throws `std::runtime_error` for a glyph that no atlas of the device holds.
    [[nodiscard]] graphics::Device::Region add(std::uint32_t glyph, const DistanceField& box);

    // Makes the texture hold every glyph that has a place, now or as the frame ends. An atlas that grew becomes a new texture, while the draws of the earlier one keep it.
    void sync();

    // Marks a glyph that needs its exact field at once, which `finish` builds for every glyph marked.
    void hurry(std::uint32_t glyph) noexcept;
    void finish();

    // Puts the exact field that a task built in the place of the first picture, unless the glyph has it already. Throws `std::runtime_error` for a task that failed.
    void receive(std::uint32_t glyph, const core::JobSystem::Result<DistanceField>& built);

    // Hands the texture what changed since the last upload.
    void upload();

    // The pixels of the atlas from the top left corner of the place of a glyph.
    [[nodiscard]] std::span<std::uint16_t> getPixels(const Waiting& entry) noexcept;
    void markChanged(graphics::Device::Region region) noexcept;

    [[nodiscard]] std::vector<Waiting>& getWaiting() noexcept {
        return waiting;
    }
    [[nodiscard]] const std::vector<Waiting>& getWaiting() const noexcept {
        return waiting;
    }
    [[nodiscard]] const std::shared_ptr<const FontFile>& getFile() const noexcept {
        return file;
    }
    [[nodiscard]] float getScale() const noexcept {
        return scale;
    }
    [[nodiscard]] int getSpread() const noexcept {
        return spread;
    }
    [[nodiscard]] int getWidth() const noexcept {
        return width;
    }
    [[nodiscard]] const graphics::Texture& getTexture() const noexcept {
        return texture;
    }
    [[nodiscard]] core::Lifetime getLifetime() const noexcept {
        return lifetime.getLifetime();
    }

  private:
    void grow();
    // Builds the exact field of every glyph that waits, on the calling thread.
    void build();

    // Uploads the whole atlas again, for a GPU device that replaced a lost one.
    void refill();

    graphics::Device& device;
    std::shared_ptr<const FontFile> file;
    float scale = 1.0F;
    int spread = 0;
    std::weak_ptr<GlyphFields> fields;
    std::vector<std::uint16_t> pixels;
    int width = 0;
    int height = 0;
    int cursorX = 1;
    int cursorY = 1;
    int rowHeight = 0;
    graphics::Texture texture;
    std::vector<Waiting> waiting;

    // The smallest region of the atlas that holds what changed since the last upload.
    std::optional<graphics::Device::Region> changed;

    // Ends with the atlas, and with it what the tasks that still run built.
    core::LifetimeSource lifetime;
};

} // namespace haylen::text
