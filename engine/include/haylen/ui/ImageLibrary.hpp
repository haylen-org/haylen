#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/assets/Handle.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/Lifetime.hpp"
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

class Gui;

// Loads the pictures of the UI in the background. Image files become textures with the filter a theme asks for, and SVG documents become rasters of the size they draw at, made on the job system in steps a quarter of an octave apart, so a picture stays sharp at any size and density. A texture that nothing outside the library holds, such as one of a screen that closed, stays for the next screen that shows it while those textures fit a budget, and the ones asked for longest ago go first.
class ImageLibrary final {
  public:
    static constexpr int kStepsPerOctave = 4;
    // The most memory of the textures that nothing shows, and the frames between two looks for them.
    static constexpr std::size_t kSpareBudget = std::size_t{64} * 1024U * 1024U;
    static constexpr std::uint64_t kReleaseFrames = 60;

    // The seconds before a picture that failed is due again, which double with each failure up to the longest.
    static constexpr double kFirstRetryDelay = 2.0;
    static constexpr double kLongestRetryDelay = 64.0;

    ImageLibrary(assets::Manager& assetManager, graphics::Device& graphicsDevice, core::JobSystem& jobSystem, std::size_t budget = kSpareBudget);
    ~ImageLibrary();

    ImageLibrary(const ImageLibrary&) = delete;
    ImageLibrary& operator=(const ImageLibrary&) = delete;

    // Returns the texture of a picture drawn at `scale` pixels per unit of its natural size, which image files ignore, or an empty texture while it loads. An SVG document draws with the nearest raster it has until the raster of the scale arrives. A picture that failed to load is empty too, and loads again once it is due and something asks for it.
    [[nodiscard]] graphics::Texture getTexture(std::string_view path, graphics::Texture::Filter filter, float scale);

    // The natural size of a picture, the pixels of an image file or the size an SVG document gives itself, which is zero while it loads and once it failed.
    [[nodiscard]] math::Vec2 getSize(std::string_view path, graphics::Texture::Filter filter);

    // Why a picture failed to load, until a later load brings it, or null for one that loads or arrived. The filter picks nothing for a vector image.
    [[nodiscard]] const core::Failure* findFailure(std::string_view path, graphics::Texture::Filter filter) const;

    // Whether something in this frame waits for a picture that has nothing to draw yet, because it still loads. An SVG document that draws with a raster of another scale until the raster of its scale arrives counts as drawn.
    [[nodiscard]] bool isWaiting() const noexcept {
        return waitedFrame == frame;
    }

    // Counts every request for a picture that had nothing to draw yet, so a caller that compares the count before and after drawing a GUI knows whether that GUI waits for a picture.
    [[nodiscard]] std::uint64_t getWaits() const noexcept {
        return waits;
    }

    // Whether a GUI that laid out or drew since the count of the waits was `waitsBefore` waits for a picture. A GUI keeps its layout and its paint until a picture arrives, so one that asked in an earlier frame still waits while nothing arrived since.
    [[nodiscard]] bool keepsWaiting(const Gui& gui, std::uint64_t waitsBefore);

    // Forgets a GUI that unmounted.
    void forget(const Gui& gui) noexcept;

    // Counts the changes of the named images, whose sizes the layout of the GUIs reads.
    [[nodiscard]] std::uint64_t getRevision() const noexcept {
        return revision;
    }

    // Counts the pictures, documents and rasters that arrived or failed, and those that are due again after a failure, so the GUIs lay out again and record again what they painted before.
    [[nodiscard]] std::uint64_t getArrivals() const noexcept {
        return arrivals;
    }

    // Counts the frames that tell which textures were asked for last, once in `kReleaseFrames` releases those that nothing shows beyond the budget, and makes the pictures that failed due again as the app time in seconds passes their delay.
    void beginFrame(double time);

    // Makes every picture that failed due at once, such as once the device is back on the network.
    void retryFailures() noexcept;

    // Releases every texture that nothing shows, as a low memory warning of the system asks.
    void releaseUnshown();

    // Gives an image made at run time a name that every image value of the UI takes, such as the texture of a render target that a minimap renders into or a vector image built in code, until the owner ends or the connection is disconnected. The image added last under a name answers it, and the one before it answers again once that one leaves. An owner holds one image of a name, so another one of the same owner, or of none, takes the place of the one before it. Names start with `@` and hold no `/`, which every path of the content of a plugin does. Throws `std::invalid_argument` for another name or an empty source.
    core::Connection addTexture(std::string_view name, graphics::Texture texture, core::Lifetime owner = {});
    core::Connection addVector(std::string_view name, graphics::VectorImage image, core::Lifetime owner = {});

    [[nodiscard]] static bool isNamed(std::string_view path) noexcept;
    // Tells whether the UI draws a path through the vector images: a name that `addVector` gave, or a file whose extension loads as the asset type `vectorImage`, such as an SVG document or a file of a format of a plugin.
    [[nodiscard]] bool isVector(std::string_view path) const;
    [[nodiscard]] static int getStep(float scale) noexcept;
    [[nodiscard]] static float getStepScale(int step) noexcept;

    // The bytes of the textures of the pictures that the library holds, those of names aside.
    [[nodiscard]] std::size_t getBytes() const noexcept;

  private:
    // Marks this frame as one that asked for a picture with nothing to draw yet.
    void markWaiting() noexcept;

    // Why the last load of a picture failed, how many failed in a row and when the picture is due again.
    struct Attempts {
        std::optional<core::Failure> failure{};
        int failed = 0;
        double due = 0.0;
    };

    // A picture file, with the handle of its load until the load ends.
    struct File {
        graphics::Texture texture{};
        Attempts attempts{};
        std::uint64_t frame = 0;
        std::optional<assets::Handle<graphics::Texture>> load{};
    };

    struct Raster {
        graphics::Texture texture;
        std::uint64_t frame = 0;
    };

    struct Vector {
        graphics::VectorImage image;
        Attempts attempts{};
        std::optional<assets::Handle<graphics::VectorImage>> load{};
        std::map<int, Raster> rasters{};
        std::set<int> pending{};
    };

    // An image made at run time, a texture or a vector image, with the link of its connection.
    struct Named;

    // A texture that nothing shows, with the frame that asked for it last.
    struct Spare {
        std::uint64_t frame = 0;
        std::size_t bytes = 0;
        graphics::Texture* texture = nullptr;
    };

    [[nodiscard]] File& requestFile(std::string_view path, graphics::Texture::Filter filter);
    void load(const std::string& path, graphics::Texture::Filter filter, File& file);
    void load(const std::string& path, Vector& vector);

    // Keeps the reason and counts an arrival, and the log names the first failure of a row alone.
    void fail(std::string_view path, Attempts& attempts, core::Failure failure);
    [[nodiscard]] bool isDue(const Attempts& attempts) const noexcept {
        return attempts.failure && now >= attempts.due;
    }
    // Finds when the next picture that failed is due after the time of the frame.
    void scheduleRetry() noexcept;
    core::Connection add(const std::shared_ptr<Named>& image);
    void remove(const Named& image);

    // The image that answers a name, or null when none does.
    [[nodiscard]] const Named* findNamed(std::string_view name) const noexcept;
    [[nodiscard]] const Named& requireNamed(std::string_view name) const;
    [[nodiscard]] const std::shared_ptr<Vector>& requestVector(std::string_view path);
    void requestRaster(const std::string& path, const std::shared_ptr<Vector>& vector, int step);
    [[nodiscard]] int clampStep(const graphics::VectorImage& image, int step) const noexcept;
    // Whether the library alone holds the texture, so no draw, recording or script shows it.
    [[nodiscard]] static bool isSpare(const graphics::Texture& texture) noexcept;
    void release(std::size_t budget);

    // Calls the function with every vector image, those of the files and those of the names.
    template <typename Visit> void visitVectors(const Visit& visit) const;

    assets::Manager& assets;
    graphics::Device& device;
    core::JobSystem& jobs;
    std::array<std::map<std::string, File, std::less<>>, 2> files;
    std::map<std::string, std::shared_ptr<Vector>, std::less<>> vectors;
    std::map<std::string, std::vector<std::shared_ptr<Named>>, std::less<>> named;
    core::LifetimeSource lifetime;
    std::size_t spareBudget;
    std::vector<Spare> spares;
    std::uint64_t frame = 1;
    std::uint64_t waitedFrame = 0;
    std::uint64_t waits = 0;
    std::uint64_t revision = 0;
    std::uint64_t arrivals = 0;

    // The app time of the frame and the time at which the next picture that failed is due.
    double now = 0.0;
    double nextDue = std::numeric_limits<double>::infinity();

    // The GUIs that wait for a picture since the count of the arrivals was `waitedArrivals`.
    std::vector<const Gui*> waiting;
    std::uint64_t waitedArrivals = 0;
};

} // namespace haylen::ui
