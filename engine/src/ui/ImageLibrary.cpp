#include "haylen/ui/ImageLibrary.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>
#include <vector>

#include "haylen/assets/LoadError.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/JobSystem.hpp"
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
        const graphics::Texture& texture = requestFile(path, filter).texture;
        if (!texture.isValid()) {
            markWaiting();
        }

        return texture;
    }

    Vector& vector = requestVector(path);
    if (!vector.image.isValid()) {
        markWaiting();
        return {};
    }

    const int step = clampStep(vector.image, getStep(std::max(scale, 1.0F / 64.0F)));
    const auto exact = vector.rasters.find(step);
    if (exact != vector.rasters.end()) {
        exact->second.frame = frame;
        return exact->second.texture;
    }

    requestRaster(std::string(path), vector, step);

    if (vector.rasters.empty()) {
        markWaiting();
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
        const graphics::Texture& texture = requestFile(path, filter).texture;
        if (!texture.isValid()) {
            markWaiting();
            return {};
        }

        return texture.getSize();
    }

    const Vector& vector = requestVector(path);
    if (!vector.image.isValid()) {
        markWaiting();
        return {};
    }

    return vector.image.getSize();
}

void ImageLibrary::markWaiting() noexcept {
    waitedFrame = frame;
    ++waits;
}

void ImageLibrary::beginFrame() {
    ++frame;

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
    if (const auto found = loaded.find(path); found != loaded.end()) {
        if (!found->second.error.empty()) {
            throw std::runtime_error("The UI image \"" + std::string(path) + "\" could not be loaded. " + found->second.error);
        }

        found->second.frame = frame;
        return found->second;
    }

    File& file = loaded.emplace(std::string(path), File{.texture = {}, .error = {}, .frame = frame}).first->second;
    file.load = assets.loadAsync<graphics::Texture>("texture", path, {.options = graphics::TextureAssetOptions::write({.filter = filter})});

    // clang-format off
    file.load->onDone([this, key = std::string(path), filter](const assets::Handle<graphics::Texture>& done) {
        File& entry = files[static_cast<std::size_t>(filter)][key];
        if (const assets::LoadError* error = done.getError()) {
            entry.error = error->what();
        } else {
            entry.texture = done.get();
        }

        entry.load.reset();
        ++arrivals;
    }, lifetime.getLifetime());
    // clang-format on

    return file;
}

ImageLibrary::Vector& ImageLibrary::requestVector(std::string_view path) {
    if (const auto found = vectors.find(path); found != vectors.end()) {
        if (!found->second.error.empty()) {
            throw std::runtime_error("The UI image \"" + std::string(path) + "\" could not be loaded. " + found->second.error);
        }

        return found->second;
    }

    Vector& vector = vectors.emplace(std::string(path), Vector{}).first->second;
    vector.load = assets.loadAsync<graphics::VectorImage>("vectorImage", path);

    // clang-format off
    vector.load->onDone([this, key = std::string(path)](const assets::Handle<graphics::VectorImage>& done) {
        Vector& entry = vectors[key];
        if (const assets::LoadError* error = done.getError()) {
            entry.error = error->what();
        } else {
            entry.image = done.get();
        }

        entry.load.reset();
        ++arrivals;
    }, lifetime.getLifetime());
    // clang-format on

    return vector;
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

        ++arrivals;
        if (!result.isOk()) {
            entry.error = std::move(result).getFailure().message;
            return;
        }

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
        std::erase_if(loaded, [](const auto& entry) { return !entry.second.texture.isValid() && entry.second.error.empty() && !entry.second.load; });
    }

    for (auto& [path, vector] : vectors) {
        std::erase_if(vector.rasters, [](const auto& entry) { return !entry.second.texture.isValid(); });
    }
}

} // namespace haylen::ui
