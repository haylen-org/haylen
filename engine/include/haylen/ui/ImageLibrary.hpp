#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/assets/Handle.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/VectorImage.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::assets {
class Manager;
}

namespace haylen::core {
class JobSystem;
}

namespace haylen::graphics {
class Device;
}

namespace haylen::ui {

// Loads the pictures of the UI in the background. Image files become textures with the filter a theme asks for, and SVG documents become rasters of the size they draw at, made on the job system in steps a quarter of an octave apart, so a picture stays sharp at any size and density. A texture that nothing outside the library holds, such as one of a screen that closed, stays for the next screen that shows it while those textures fit a budget, and the ones asked for longest ago go first.
class ImageLibrary final {
  public:
    static constexpr int kStepsPerOctave = 4;
    // The most memory of the textures that nothing shows, and the frames between two looks for them.
    static constexpr std::size_t kSpareBudget = std::size_t{64} * 1024U * 1024U;
    static constexpr std::uint64_t kReleaseFrames = 60;

    ImageLibrary(assets::Manager& assetManager, graphics::Device& graphicsDevice, core::JobSystem& jobSystem, std::size_t budget = kSpareBudget);

    ImageLibrary(const ImageLibrary&) = delete;
    ImageLibrary& operator=(const ImageLibrary&) = delete;

    // Returns the texture of a picture drawn at `scale` pixels per unit of its natural size, which image files ignore, or an empty texture while it loads. An SVG document draws with the nearest raster it has until the raster of the scale arrives. Throws once the picture failed to load.
    [[nodiscard]] graphics::Texture getTexture(std::string_view path, graphics::Texture::Filter filter, float scale);

    // The natural size of a picture, the pixels of an image file or the size an SVG document gives itself, which is zero while it loads. Throws once the picture failed to load.
    [[nodiscard]] math::Vec2 getSize(std::string_view path, graphics::Texture::Filter filter);

    // Whether the UI asked in this frame for a picture that had nothing to draw yet, because it still loads. An SVG document that draws with a raster of another scale until the raster of its scale arrives counts as drawn.
    [[nodiscard]] bool isWaiting() const noexcept {
        return waitedFrame == frame;
    }

    // Counts every request for a picture that had nothing to draw yet, so a caller that compares the count before and after drawing a GUI knows whether that GUI waits for a picture.
    [[nodiscard]] std::uint64_t getWaits() const noexcept {
        return waits;
    }

    // Counts the changes of the named images, whose sizes the layout of the GUIs reads.
    [[nodiscard]] std::uint64_t getRevision() const noexcept {
        return revision;
    }

    // Counts the pictures, documents and rasters that arrived or failed, so the GUIs record again what they painted while those loaded.
    [[nodiscard]] std::uint64_t getArrivals() const noexcept {
        return arrivals;
    }

    // Counts the frames that tell which textures were asked for last, and once in `kReleaseFrames` releases those that nothing shows beyond the budget.
    void beginFrame();

    // Releases every texture that nothing shows, as a low memory warning of the system asks.
    void releaseUnshown();

    // Gives an image made at run time a name that every image value of the UI takes, such as the texture of a render target that a minimap renders into or a vector image built in code, in place of the image of that name. Names start with `@` and hold no `/`, which every path of the content of a plugin does. Throws `std::invalid_argument` for another name or an empty source.
    void setTexture(std::string_view name, graphics::Texture texture);
    void setVector(std::string_view name, graphics::VectorImage image);
    void remove(std::string_view name);

    [[nodiscard]] static bool isNamed(std::string_view path) noexcept;
    // Tells whether the UI draws a path through the vector images: a name that `setVector` gave, or a file whose extension loads as the asset type `vectorImage`, such as an SVG document or a file of a format of a plugin.
    [[nodiscard]] bool isVector(std::string_view path) const;
    [[nodiscard]] static int getStep(float scale) noexcept;
    [[nodiscard]] static float getStepScale(int step) noexcept;

    // The bytes of the textures of the pictures that the library holds, those of names aside.
    [[nodiscard]] std::size_t getBytes() const noexcept;

  private:
    // Marks this frame as one that asked for a picture with nothing to draw yet.
    void markWaiting() noexcept;

    // A picture file, with the handle of its load until the load ends.
    struct File {
        graphics::Texture texture;
        std::string error;
        std::uint64_t frame = 0;
        std::optional<assets::Handle<graphics::Texture>> load{};
    };

    struct Raster {
        graphics::Texture texture;
        std::uint64_t frame = 0;
    };

    struct Vector {
        graphics::VectorImage image;
        std::string error{};
        std::optional<assets::Handle<graphics::VectorImage>> load{};
        std::map<int, Raster> rasters{};
        std::set<int> pending{};
    };

    // A texture that nothing shows, with the frame that asked for it last.
    struct Spare {
        std::uint64_t frame = 0;
        std::size_t bytes = 0;
        graphics::Texture* texture = nullptr;
    };

    [[nodiscard]] File& requestFile(std::string_view path, graphics::Texture::Filter filter);
    static void checkName(std::string_view name);
    [[nodiscard]] const graphics::Texture& requireTexture(std::string_view name) const;
    [[nodiscard]] Vector& requestVector(std::string_view path);
    void requestRaster(const std::string& path, Vector& vector, int step);
    [[nodiscard]] int clampStep(const graphics::VectorImage& image, int step) const noexcept;
    // Whether the library alone holds the texture, so no draw, recording or script shows it.
    [[nodiscard]] static bool isSpare(const graphics::Texture& texture) noexcept;
    void release(std::size_t budget);

    assets::Manager& assets;
    graphics::Device& device;
    core::JobSystem& jobs;
    std::array<std::map<std::string, File, std::less<>>, 2> files;
    std::map<std::string, Vector, std::less<>> vectors;
    std::map<std::string, graphics::Texture, std::less<>> named;
    core::LifetimeSource lifetime;
    std::size_t spareBudget;
    std::vector<Spare> spares;
    std::uint64_t frame = 1;
    std::uint64_t waitedFrame = 0;
    std::uint64_t waits = 0;
    std::uint64_t revision = 0;
    std::uint64_t arrivals = 0;
};

} // namespace haylen::ui
