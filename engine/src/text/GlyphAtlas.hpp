#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/TaskHandle.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Texture.hpp"
#include "text/DistanceField.hpp"
#include "text/FontFile.hpp"

namespace haylen::text {

class GlyphFields;

// The pages that hold the distance fields of the glyphs of one font file, which pack them in shelves and never move one. The last page grows as glyphs come, up to `kPageSide`, and then another one starts. A page keeps its number for good, so what kept the place of a glyph asks by the number whether that place still stands. The `GlyphFields` of the engine bound the memory of every atlas together and let go of the pages that drew longest ago. A glyph takes its place at once, and they fill it before the frame that draws it reaches the GPU. An atlas without them builds every field itself as it syncs and keeps every page.
class GlyphAtlas final {
  public:
    // The largest side of a page in pixels, which bounds what one growth copies and sends to the GPU. A glyph that needs more takes a page of its own size, and an atlas that starts larger keeps its size.
    static constexpr int kPageSide = 2048;

    // Where a glyph lies: the number of its page and its region there.
    struct Place {
        std::uint32_t page = 0;
        graphics::Device::Region region{};
    };

    // What the place of a glyph holds: nothing, the first picture that stands for its field, or the exact field.
    enum class Image : std::uint8_t {
        None,
        Picture,
        Exact,
    };

    // A glyph whose place does not hold its exact field yet, in the order the glyphs came, with the task that builds the field while the first picture shows.
    struct Waiting {
        std::uint32_t glyph = 0;
        std::uint32_t page = 0;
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
    // The pages count from the first number, so the atlas of another file of the font never takes the number of an earlier page.
    GlyphAtlas(graphics::Device& graphicsDevice, std::shared_ptr<const FontFile> fontFile, float pixelScale, int spreadPixels, int size, std::weak_ptr<GlyphFields> glyphFields, std::uint32_t firstPage = 0);
    ~GlyphAtlas();

    GlyphAtlas(const GlyphAtlas&) = delete;
    GlyphAtlas& operator=(const GlyphAtlas&) = delete;

    // Gives a glyph its place, whose box `DistanceField::measure` returned. Throws `std::runtime_error` for a glyph that no atlas of the device holds.
    [[nodiscard]] Place add(std::uint32_t glyph, const DistanceField& box);

    // Whether the atlas still has the page of a number.
    [[nodiscard]] bool holds(std::uint32_t page) const noexcept {
        return findPage(page) != nullptr;
    }

    // The texture of a page, or null once the atlas let go of the page. Drawing from it keeps the page through this frame and the next one.
    [[nodiscard]] const graphics::Texture* draw(std::uint32_t page) noexcept;
    [[nodiscard]] const graphics::Texture* findTexture(std::uint32_t page) const noexcept;

    // The number that the next page takes.
    [[nodiscard]] std::uint32_t getNextPage() const noexcept {
        return nextPage;
    }

    // The memory of the pages, on the GPU and in the copy that the atlas keeps of each one.
    [[nodiscard]] std::size_t getBytes() const noexcept;

    // The frame in which the page that drew longest ago last drew, among the pages that may go: those whose glyphs all have their exact fields and that drew neither in the frame nor in the one before it.
    [[nodiscard]] std::optional<std::uint64_t> findOldest(std::uint64_t frame) const noexcept;

    // Lets go of the page that drew longest ago. Whatever still draws from its texture keeps it.
    void dropOldest(std::uint64_t frame) noexcept;

    // Makes the textures hold every glyph that has a place, now or as the frame ends. A page that grew becomes a new texture, while the draws of the earlier one keep it.
    void sync();

    // Marks a glyph that needs its exact field at once, which `finish` builds for every glyph marked.
    void hurry(std::uint32_t glyph) noexcept;
    void finish();

    // Puts the exact field that a task built in the place of the first picture, unless the glyph has it already. Throws `std::runtime_error` for a task that failed.
    void receive(std::uint32_t glyph, const core::Result<DistanceField>& built);

    // Hands the textures what changed since the last upload.
    void upload();

    // The pixels of the page of a glyph from the top left corner of its place, and the pixels from one row to the next.
    [[nodiscard]] std::span<std::uint16_t> getPixels(const Waiting& entry) noexcept;
    [[nodiscard]] int getStride(const Waiting& entry) const noexcept;
    void markChanged(const Waiting& entry);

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
    [[nodiscard]] core::Lifetime getLifetime() const noexcept {
        return lifetime.getLifetime();
    }

  private:
    struct Page {
        std::uint32_t number = 0;
        std::vector<std::uint16_t> pixels;
        int width = 0;
        int height = 0;
        int cursorX = 1;
        int cursorY = 1;
        int rowHeight = 0;
        graphics::Texture texture{};

        // The last frame that drew from the page or gave it a glyph.
        std::uint64_t frame = 0;

        // The regions that hold what changed since the last upload, in the order the changes came.
        std::vector<graphics::Device::Region> changed{};
    };

    // The most regions of a page that one upload sends, each a write of its own on the GPU.
    static constexpr std::size_t kMostRegions = 64;

    [[nodiscard]] static std::int64_t getArea(graphics::Device::Region region) noexcept;

    // The next power of two, at most the largest side of a texture. The text program moves a point of a glyph to an exact place of the page, which a side of a power of two keeps exact.
    [[nodiscard]] static int roundUp(int side, int most) noexcept;

    [[nodiscard]] static std::size_t countBytes(int width, int height) noexcept;
    [[nodiscard]] Page* findPage(std::uint32_t number) noexcept;
    [[nodiscard]] const Page* findPage(std::uint32_t number) const noexcept;
    [[nodiscard]] bool canDrop(const Page& page, std::uint64_t frame) const noexcept;
    [[nodiscard]] std::vector<Page>::const_iterator findOldestPage(std::uint64_t frame) const noexcept;

    // Moves the cursor of a page to where the box fits and returns whether it does.
    [[nodiscard]] static bool findPlace(Page& page, const DistanceField& box) noexcept;

    // Doubles the shorter side of the last page up to the side, and returns false for a page that reached it.
    [[nodiscard]] bool grow(int side);
    void addPage();
    void makeRoom(std::size_t bytes);
    [[nodiscard]] std::uint64_t getFrame() const;

    // Builds the exact field of every glyph that waits, on the calling thread.
    void build();

    // Uploads every page again, for a GPU device that replaced a lost one.
    void refill();

    graphics::Device& device;
    std::shared_ptr<const FontFile> file;
    float scale = 1.0F;
    int spread = 0;
    std::weak_ptr<GlyphFields> fields;
    int firstSide = 0;
    std::uint32_t nextPage = 0;
    std::vector<Page> pages;
    std::vector<Waiting> waiting;

    // Ends with the atlas, and with it what the tasks that still run built.
    core::LifetimeSource lifetime;
};

} // namespace haylen::text
