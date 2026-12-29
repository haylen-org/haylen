#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <unordered_map>
#include <utility>
#include <vector>

#include "haylen/core/LifetimeSource.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/VectorImage.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::graphics {
class Device;
}

namespace haylen::graphics2d {

// Keeps the rasters of vector images in pages of one dynamic texture each, so the draws of many images at many sizes share a few textures and batch together. Scales come in steps a quarter of an octave apart, and every draw takes the raster of the step that covers its scale. The first raster of an image is made at once on the frame thread, so the image shows from its first draw, and every other step is made on the task pool while the nearest step the atlas holds draws in its place. Pages pack their rasters in shelves, and a raster larger than a page takes a page of its own, no larger than the raster, which leaves once no frame drew it for a while, so a slow zoom keeps no step that it passed. No page is larger than `kMaxPageSize` pixels on a side, so an image drawn larger than that draws the raster of the largest step that fits, stretched. A page that fills up starts another one, and once the atlas holds as many pages as it may, the page that drew longest ago starts over with a new texture.
class VectorAtlas2D final {
  public:
    struct Raster {
        graphics::Texture texture;
        math::Rect2D source;
    };

    static constexpr int kStepsPerOctave = 4;
    static constexpr int kPageSize = 1024;
    static constexpr int kMaxPageSize = 4096;
    static constexpr std::size_t kMaxPages = 8;

    // The frames after the last draw of a raster with a page of its own that the page stays.
    static constexpr std::uint64_t kIdleFrames = 600;

    VectorAtlas2D(graphics::Device& graphicsDevice, core::JobSystem& jobSystem);
    ~VectorAtlas2D();

    VectorAtlas2D(const VectorAtlas2D&) = delete;
    VectorAtlas2D& operator=(const VectorAtlas2D&) = delete;

    // Returns the raster of an image for a scale in pixels per unit of the image, marking its page as drawn in the frame.
    [[nodiscard]] Raster find(const graphics::VectorImage& image, float scale, std::uint64_t frame);

    // Hands the pages whose pixels changed to the device, which sends them with the next upload, and lets the large pages go that no frame drew for a while.
    void stage();

    // Returns the step whose scale covers a scale, and the scale of a step.
    [[nodiscard]] static int stepOf(float scale) noexcept;
    [[nodiscard]] static float scaleOf(int step) noexcept;

    [[nodiscard]] std::size_t getPageCount() const noexcept {
        return static_cast<std::size_t>(std::ranges::count_if(pages, [](const Page& page) { return page.width > 0; }));
    }
    [[nodiscard]] std::size_t getPendingCount() const noexcept {
        return pending.size();
    }

  private:
    struct Entry {
        std::size_t page = 0;
        math::Rect2D source;
    };

    // A page without a size holds nothing, and the next page that starts takes its place, since the entries name pages by their places.
    struct Page {
        graphics::Texture texture{};
        std::vector<std::uint8_t> pixels;
        int width = 0;
        int height = 0;
        int cursorX = 1;
        int cursorY = 1;
        int rowHeight = 0;
        std::uint64_t frame = 0;

        // The smallest region of the page that holds the rasters placed since the last upload.
        std::optional<graphics::Device::Region> changed{};
        std::vector<std::pair<std::uint32_t, int>> rasters{};
    };

    // Lets rasters finished on the task pool find the atlas only while it lives.
    struct Link {
        VectorAtlas2D* atlas = nullptr;
    };

    [[nodiscard]] int clampStep(const graphics::VectorImage& image, int step) const noexcept;
    void request(const graphics::VectorImage& image, int step);
    static void rasterize(const std::weak_ptr<Link>& owner, const graphics::VectorImage& image, int step, core::JobSystem& queue);
    static void receive(const std::weak_ptr<Link>& owner, std::uint32_t id, int step, const graphics::Image& raster);
    const Entry& place(std::uint32_t image, int step, const graphics::Image& raster, std::uint64_t frame);
    [[nodiscard]] std::size_t findRoom(int width, int height, std::uint64_t frame);
    void startPage(std::size_t index, int width, int height);

    // Forgets the rasters of a page and lets its texture and its pixels go.
    void clearPage(std::size_t index);

    // Hands every page to the device again, for a GPU device that replaced a lost one.
    void refill();

    graphics::Device& device;
    core::JobSystem& jobs;
    std::vector<Page> pages;
    std::unordered_map<std::uint32_t, std::map<int, Entry>> images;
    std::set<std::pair<std::uint32_t, int>> pending;
    std::shared_ptr<Link> link = std::make_shared<Link>(Link{this});
    std::uint64_t currentFrame = 0;
    core::LifetimeSource lifetime;
};

} // namespace haylen::graphics2d
