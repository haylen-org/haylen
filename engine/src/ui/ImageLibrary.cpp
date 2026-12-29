#include "haylen/ui/ImageLibrary.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

#include "haylen/assets/LoadError.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureAssetOptions.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/graphics/VectorImage.hpp"

namespace haylen::ui {

ImageLibrary::ImageLibrary(assets::Manager& assetManager, graphics::Device& graphicsDevice, core::JobSystem& jobSystem, std::size_t budget) : assets(assetManager), device(graphicsDevice), jobs(jobSystem), spareBudget(budget) {}

// What the UI drew once answers without asking the asset types, so a frame that draws it again allocates nothing.
bool ImageLibrary::isVector(std::string_view path) const {
    if (vectors.contains(path)) {
        return true;
    }

    const bool texture = isNamed(path) || std::ranges::any_of(files, [path](const auto& loaded) { return loaded.contains(path); });
    return !texture && assets.findTypeForPath(path) == "vectorImage";
}

int ImageLibrary::getStep(float scale) noexcept {
    return static_cast<int>(std::ceil(std::log2(scale) * static_cast<float>(kStepsPerOctave) - 0.001F));
}

float ImageLibrary::getStepScale(int step) noexcept {
    return std::exp2(static_cast<float>(step) / static_cast<float>(kStepsPerOctave));
}

// A file of the content of a plugin starts with `@` too, and its path holds a `/` after the id of the plugin.
bool ImageLibrary::isNamed(std::string_view path) noexcept {
    return path.starts_with('@') && path.find('/') == std::string_view::npos;
}

void ImageLibrary::checkName(std::string_view name) {
    if (!isNamed(name) || name.size() < 2) {
        throw std::invalid_argument("A UI image made at run time has a name that starts with \"@\" and holds no \"/\", such as \"@minimap\", not \"" + std::string(name) + "\".");
    }
}

void ImageLibrary::setTexture(std::string_view name, graphics::Texture texture) {
    checkName(name);
    ++revision;

    if (!texture.isValid()) {
        throw std::invalid_argument("The UI image \"" + std::string(name) + "\" needs a texture.");
    }

    remove(name);
    named.insert_or_assign(std::string(name), std::move(texture));
}

// A vector image set in code rasterizes for the pixels it covers like an SVG file of the package.
void ImageLibrary::setVector(std::string_view name, graphics::VectorImage image) {
    checkName(name);
    ++revision;

    if (!image.isValid()) {
        throw std::invalid_argument("The UI image \"" + std::string(name) + "\" needs a vector image.");
    }

    remove(name);
    vectors.insert_or_assign(std::string(name), Vector{.image = std::move(image)});
}

void ImageLibrary::remove(std::string_view name) {
    if (const auto found = named.find(name); found != named.end()) {
        named.erase(found);
        ++revision;
    }

    if (const auto found = vectors.find(name); found != vectors.end()) {
        vectors.erase(found);
    }
}

const graphics::Texture& ImageLibrary::requireTexture(std::string_view name) const {
    const auto found = named.find(name);
    if (found == named.end()) {
        throw std::runtime_error("The UI image \"" + std::string(name) + "\" could not be loaded. No image of that name was set with \"ui.setImage\".");
    }

    return found->second;
}

graphics::Texture ImageLibrary::getTexture(std::string_view path, graphics::Texture::Filter filter, float scale) {
    if (isNamed(path) && !vectors.contains(path)) {
        return requireTexture(path);
    }

    if (!isVector(path)) {
        const File& file = requestFile(path, filter);
        if (!file.texture.isValid() && !file.attempts.failure) {
            markWaiting();
        }

        return file.texture;
    }

    Vector& vector = requestVector(path);
    if (!vector.image.isValid()) {
        if (!vector.attempts.failure) {
            markWaiting();
        }

        return {};
    }

    const int step = clampStep(vector.image, getStep(std::max(scale, 1.0F / 64.0F)));
    const auto exact = vector.rasters.find(step);
    if (exact != vector.rasters.end()) {
        exact->second.frame = frame;
        return exact->second.texture;
    }

    // A document whose raster failed draws with those it has until it is due again.
    const bool failed = vector.attempts.failure.has_value();
    if (!failed || isDue(vector.attempts)) {
        requestRaster(std::string(path), vector, step);
    }

    if (vector.rasters.empty()) {
        if (!failed) {
            markWaiting();
        }

        return {};
    }

    // Until the raster of the step arrives, the nearest step the picture has draws in its place.
    const auto above = vector.rasters.lower_bound(step);
    const auto below = above == vector.rasters.begin() ? above : std::prev(above);
    Raster& nearest = above == vector.rasters.end() || step - below->first <= above->first - step ? below->second : above->second;
    nearest.frame = frame;
    return nearest.texture;
}

math::Vec2 ImageLibrary::getSize(std::string_view path, graphics::Texture::Filter filter) {
    if (isNamed(path) && !vectors.contains(path)) {
        return requireTexture(path).getSize();
    }

    if (!isVector(path)) {
        const File& file = requestFile(path, filter);
        if (file.texture.isValid()) {
            return file.texture.getSize();
        }

        if (!file.attempts.failure) {
            markWaiting();
        }

        return {};
    }

    const Vector& vector = requestVector(path);
    if (!vector.image.isValid()) {
        if (!vector.attempts.failure) {
            markWaiting();
        }

        return {};
    }

    return vector.image.getSize();
}

void ImageLibrary::markWaiting() noexcept {
    waitedFrame = frame;
    ++waits;
}

bool ImageLibrary::keepsWaiting(const Gui& gui, std::uint64_t waitsBefore) {
    if (waitedArrivals != arrivals) {
        waiting.clear();
        waitedArrivals = arrivals;
    }

    const bool known = std::ranges::find(waiting, &gui) != waiting.end();
    if (waits == waitsBefore) {
        if (known) {
            markWaiting();
        }

        return known;
    }

    if (!known) {
        waiting.push_back(&gui);
    }

    return true;
}

void ImageLibrary::forget(const Gui& gui) noexcept {
    std::erase(waiting, &gui);
}

void ImageLibrary::beginFrame(double time) {
    ++frame;
    now = time;

    // The GUIs lay out again, so those that still show a picture that is due ask for it.
    if (now >= nextDue) {
        ++arrivals;
        scheduleRetry();
    }

    if (frame % kReleaseFrames == 0) {
        release(spareBudget);
    }
}

void ImageLibrary::releaseUnshown() {
    release(0);
}

// Image files load in the background with a filter, and each filter keeps its own textures, so a theme with another image filter loads the pictures again with it.
ImageLibrary::File& ImageLibrary::requestFile(std::string_view path, graphics::Texture::Filter filter) {
    std::map<std::string, File, std::less<>>& loaded = files[static_cast<std::size_t>(filter)];
    const auto found = loaded.find(path);
    if (found == loaded.end()) {
        File& file = loaded.emplace(std::string(path), File{}).first->second;
        file.frame = frame;
        load(std::string(path), filter, file);
        return file;
    }

    File& file = found->second;
    file.frame = frame;
    if (isDue(file.attempts) && !file.load) {
        load(found->first, filter, file);
    }

    return file;
}

void ImageLibrary::load(const std::string& path, graphics::Texture::Filter filter, File& file) {
    file.load = assets.loadAsync<graphics::Texture>("texture", path, {.options = graphics::TextureAssetOptions::write({.filter = filter})});

    // clang-format off
    file.load->onDone([this, path, filter](const assets::Handle<graphics::Texture>& done) {
        File& entry = files[static_cast<std::size_t>(filter)][path];
        if (const assets::LoadError* error = done.getError()) {
            fail(path, entry.attempts, error->getFailure());
        } else {
            entry.texture = done.get();
            entry.attempts = {};
            ++arrivals;
        }

        entry.load.reset();
    }, lifetime.getLifetime());
    // clang-format on
}

ImageLibrary::Vector& ImageLibrary::requestVector(std::string_view path) {
    const auto found = vectors.find(path);
    if (found == vectors.end()) {
        Vector& vector = vectors.emplace(std::string(path), Vector{}).first->second;
        load(std::string(path), vector);
        return vector;
    }

    Vector& vector = found->second;
    if (isDue(vector.attempts) && !vector.image.isValid() && !vector.load) {
        load(found->first, vector);
    }

    return vector;
}

void ImageLibrary::load(const std::string& path, Vector& vector) {
    vector.load = assets.loadAsync<graphics::VectorImage>("vectorImage", path);

    // clang-format off
    vector.load->onDone([this, path](const assets::Handle<graphics::VectorImage>& done) {
        Vector& entry = vectors[path];
        if (const assets::LoadError* error = done.getError()) {
            fail(path, entry.attempts, error->getFailure());
        } else {
            entry.image = done.get();
            entry.attempts = {};
            ++arrivals;
        }

        entry.load.reset();
    }, lifetime.getLifetime());
    // clang-format on
}

void ImageLibrary::fail(std::string_view path, Attempts& attempts, core::Failure failure) {
    if (attempts.failed == 0) {
        core::Log::error("The UI image \"{}\" could not be loaded, so its place stays empty until a later try brings it. {}", path, failure.message);
        ++arrivals;
    }

    attempts.failure = std::move(failure);
    attempts.due = now + std::min(std::ldexp(kFirstRetryDelay, attempts.failed), kLongestRetryDelay);
    ++attempts.failed;
    nextDue = std::min(nextDue, attempts.due);
}

const core::Failure* ImageLibrary::findFailure(std::string_view path, graphics::Texture::Filter filter) const {
    const auto& loaded = files[static_cast<std::size_t>(filter)];
    if (const auto file = loaded.find(path); file != loaded.end() && file->second.attempts.failure) {
        return &*file->second.attempts.failure;
    }

    const auto vector = vectors.find(path);
    return vector != vectors.end() && vector->second.attempts.failure ? &*vector->second.attempts.failure : nullptr;
}

void ImageLibrary::scheduleRetry() noexcept {
    nextDue = std::numeric_limits<double>::infinity();
    // clang-format off
    const auto consider = [this](const Attempts& attempts) {
        if (attempts.failure && attempts.due > now) {
            nextDue = std::min(nextDue, attempts.due);
        }
    };
    // clang-format on

    for (const auto& loaded : files) {
        for (const auto& [path, file] : loaded) {
            consider(file.attempts);
        }
    }

    for (const auto& [path, vector] : vectors) {
        consider(vector.attempts);
    }
}

void ImageLibrary::retryFailures() noexcept {
    for (auto& loaded : files) {
        for (auto& [path, file] : loaded) {
            file.attempts.due = 0.0;
        }
    }

    for (auto& [path, vector] : vectors) {
        vector.attempts.due = 0.0;
    }

    nextDue = 0.0;
}

void ImageLibrary::requestRaster(const std::string& path, Vector& vector, int step) {
    if (!vector.pending.insert(step).second) {
        return;
    }

    // clang-format off
    jobs.run([image = vector.image, step] {
        return image.rasterize(getStepScale(step));
    }, [this, path, step, image = vector.image](core::Result<graphics::Image> result) {
        const auto found = vectors.find(path);
        if (found == vectors.end() || !(found->second.image == image)) {
            return;
        }

        Vector& entry = found->second;
        entry.pending.erase(step);

        if (!result.isOk()) {
            fail(path, entry.attempts, {.code = std::string(core::Failure::kFailed), .message = std::move(result).getFailure().message});
            return;
        }

        entry.attempts = {};
        ++arrivals;

        // A raster draws at the scale it was made for, so it needs no smaller copies.
        const graphics::Texture::Options options{.filter = graphics::Texture::Filter::Linear, .mipmaps = false};
        entry.rasters.insert_or_assign(step, Raster{.texture = device.createTexture(result.getValue(), options), .frame = frame});
    }, {.owner = lifetime.getLifetime()});
    // clang-format on
}

// A raster never outgrows the largest texture of the device.
int ImageLibrary::clampStep(const graphics::VectorImage& image, int step) const noexcept {
    const math::Vec2 size = image.getSize();
    const float largest = static_cast<float>(device.getMaxTextureSize());
    const auto largestStep = static_cast<int>(std::floor(std::log2(largest / std::max(size.x, size.y)) * static_cast<float>(kStepsPerOctave)));
    return std::min(step, largestStep);
}

std::size_t ImageLibrary::getBytes() const noexcept {
    std::size_t bytes = 0;
    for (const auto& loaded : files) {
        for (const auto& [path, file] : loaded) {
            bytes += file.texture.isValid() ? file.texture.getResource()->getBytes() : 0;
        }
    }

    for (const auto& [path, vector] : vectors) {
        for (const auto& [step, raster] : vector.rasters) {
            bytes += raster.texture.getResource()->getBytes();
        }
    }

    return bytes;
}

bool ImageLibrary::isSpare(const graphics::Texture& texture) noexcept {
    return texture.isValid() && texture.getResource().use_count() == 1;
}

// The textures asked for longest ago go first. A picture that left loads again the next time a GUI shows it, and a document keeps its shapes, which take little beside its rasters.
void ImageLibrary::release(std::size_t budget) {
    std::size_t bytes = 0;
    spares.clear();
    for (auto& loaded : files) {
        for (auto& [path, file] : loaded) {
            if (isSpare(file.texture)) {
                spares.push_back({.frame = file.frame, .bytes = file.texture.getResource()->getBytes(), .texture = &file.texture});
                bytes += spares.back().bytes;
            }
        }
    }

    for (auto& [path, vector] : vectors) {
        for (auto& [step, raster] : vector.rasters) {
            if (isSpare(raster.texture)) {
                spares.push_back({.frame = raster.frame, .bytes = raster.texture.getResource()->getBytes(), .texture = &raster.texture});
                bytes += spares.back().bytes;
            }
        }
    }

    if (bytes <= budget) {
        return;
    }

    std::ranges::sort(spares, {}, &Spare::frame);
    for (const Spare& spare : spares) {
        if (bytes <= budget) {
            break;
        }

        *spare.texture = {};
        bytes -= spare.bytes;
    }

    // What lost its texture leaves the library, so the next request loads it again.
    for (auto& loaded : files) {
        std::erase_if(loaded, [](const auto& entry) { return !entry.second.texture.isValid() && !entry.second.attempts.failure && !entry.second.load; });
    }

    for (auto& [path, vector] : vectors) {
        std::erase_if(vector.rasters, [](const auto& entry) { return !entry.second.texture.isValid(); });
    }
}

} // namespace haylen::ui
