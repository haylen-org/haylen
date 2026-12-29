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

ImageLibrary::~ImageLibrary() = default;

// The images of a name lie in the order they were added. A blocked one keeps its place and answers nothing.
struct ImageLibrary::Named final : core::Connection::Link {
    Named(ImageLibrary& holder, std::string_view given, core::Lifetime holding) : library(holder), name(given), owner(std::move(holding)) {}
    ~Named() override {
        ending.disconnect();
    }

    Named(const Named&) = delete;
    Named& operator=(const Named&) = delete;

    void disconnect() override {
        library.remove(*this);
    }
    [[nodiscard]] bool isConnected() const noexcept override {
        return !owner.isEnded();
    }
    void setBlocked(bool state) override {
        library.revision += static_cast<std::uint64_t>(blocked != state);
        blocked = state;
    }
    [[nodiscard]] bool isBlocked() const noexcept override {
        return blocked;
    }

    ImageLibrary& library;
    std::string name;
    core::Lifetime owner;
    core::Connection ending{};
    graphics::Texture texture{};
    std::shared_ptr<Vector> vector{};
    bool blocked = false;
};

template <typename Visit> void ImageLibrary::visitVectors(const Visit& visit) const {
    for (const auto& [path, vector] : vectors) {
        visit(*vector);
    }

    for (const auto& [name, images] : named) {
        for (const std::shared_ptr<Named>& image : images) {
            if (image->vector != nullptr) {
                visit(*image->vector);
            }
        }
    }
}

// What the UI drew once answers without asking the asset types, so a frame that draws it again allocates nothing.
bool ImageLibrary::isVector(std::string_view path) const {
    if (isNamed(path)) {
        const Named* image = findNamed(path);
        return image != nullptr && image->vector != nullptr;
    }

    if (vectors.contains(path)) {
        return true;
    }

    const bool texture = std::ranges::any_of(files, [path](const auto& loaded) { return loaded.contains(path); });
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

core::Connection ImageLibrary::addTexture(std::string_view name, graphics::Texture texture, core::Lifetime owner) {
    if (!texture.isValid()) {
        throw std::invalid_argument("The UI image \"" + std::string(name) + "\" needs a texture.");
    }

    const auto image = std::make_shared<Named>(*this, name, std::move(owner));
    image->texture = std::move(texture);
    return add(image);
}

// A vector image built in code rasterizes for the pixels it covers like an SVG file of the package.
core::Connection ImageLibrary::addVector(std::string_view name, graphics::VectorImage value, core::Lifetime owner) {
    if (!value.isValid()) {
        throw std::invalid_argument("The UI image \"" + std::string(name) + "\" needs a vector image.");
    }

    const auto image = std::make_shared<Named>(*this, name, std::move(owner));
    image->vector = std::make_shared<Vector>(Vector{.image = std::move(value)});
    return add(image);
}

core::Connection ImageLibrary::add(const std::shared_ptr<Named>& image) {
    if (!isNamed(image->name) || image->name.size() < 2) {
        throw std::invalid_argument("A UI image made at run time has a name that starts with \"@\" and holds no \"/\", such as \"@minimap\", not \"" + image->name + "\".");
    }

    if (image->owner.isEnded()) {
        return {};
    }

    std::vector<std::shared_ptr<Named>>& images = named[image->name];
    std::erase_if(images, [&image](const std::shared_ptr<Named>& held) { return held->owner == image->owner; });
    images.push_back(image);
    ++revision;
    image->ending = image->owner.onEnd([this, held = image.get()] { remove(*held); });
    return core::Connection(image);
}

void ImageLibrary::remove(const Named& image) {
    const auto found = named.find(image.name);
    if (found == named.end()) {
        return;
    }

    // The entry may hold the last reference to the image, whose name finds its place in the map.
    std::vector<std::shared_ptr<Named>>& images = found->second;
    const std::size_t left = std::erase_if(images, [&image](const std::shared_ptr<Named>& held) { return held.get() == &image; });
    revision += left;
    if (images.empty()) {
        named.erase(found);
    }
}

const ImageLibrary::Named* ImageLibrary::findNamed(std::string_view name) const noexcept {
    const auto found = named.find(name);
    if (found == named.end()) {
        return nullptr;
    }

    const auto answering = std::ranges::find_if(found->second.rbegin(), found->second.rend(), [](const std::shared_ptr<Named>& image) { return !image->blocked; });
    return answering == found->second.rend() ? nullptr : answering->get();
}

const ImageLibrary::Named& ImageLibrary::requireNamed(std::string_view name) const {
    const Named* image = findNamed(name);
    if (image == nullptr) {
        throw std::runtime_error("The UI image \"" + std::string(name) + "\" could not be loaded. No image of that name was added with \"ui.addImage\".");
    }

    return *image;
}

graphics::Texture ImageLibrary::getTexture(std::string_view path, graphics::Texture::Filter filter, float scale) {
    if (isNamed(path)) {
        if (const Named& image = requireNamed(path); image.vector == nullptr) {
            return image.texture;
        }
    }

    if (!isVector(path)) {
        const File& file = requestFile(path, filter);
        if (!file.texture.isValid() && !file.attempts.failure) {
            markWaiting();
        }

        return file.texture;
    }

    const std::shared_ptr<Vector>& requested = requestVector(path);
    Vector& vector = *requested;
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
        requestRaster(std::string(path), requested, step);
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
    if (isNamed(path)) {
        const Named& image = requireNamed(path);
        return image.vector == nullptr ? image.texture.getSize() : image.vector->image.getSize();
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

    const Vector& vector = *requestVector(path);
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

const std::shared_ptr<ImageLibrary::Vector>& ImageLibrary::requestVector(std::string_view path) {
    if (isNamed(path)) {
        return requireNamed(path).vector;
    }

    const auto found = vectors.find(path);
    if (found == vectors.end()) {
        const std::shared_ptr<Vector>& vector = vectors.emplace(std::string(path), std::make_shared<Vector>()).first->second;
        load(std::string(path), *vector);
        return vector;
    }

    Vector& vector = *found->second;
    if (isDue(vector.attempts) && !vector.image.isValid() && !vector.load) {
        load(found->first, vector);
    }

    return found->second;
}

void ImageLibrary::load(const std::string& path, Vector& vector) {
    vector.load = assets.loadAsync<graphics::VectorImage>("vectorImage", path);

    // clang-format off
    vector.load->onDone([this, path](const assets::Handle<graphics::VectorImage>& done) {
        Vector& entry = *vectors.at(path);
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

    const Vector* shown = nullptr;
    if (const Named* image = findNamed(path)) {
        shown = image->vector.get();
    } else if (const auto vector = vectors.find(path); vector != vectors.end()) {
        shown = vector->second.get();
    }

    return shown != nullptr && shown->attempts.failure ? &*shown->attempts.failure : nullptr;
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

    visitVectors([&consider](const Vector& vector) { consider(vector.attempts); });
}

void ImageLibrary::retryFailures() noexcept {
    for (auto& loaded : files) {
        for (auto& [path, file] : loaded) {
            file.attempts.due = 0.0;
        }
    }

    visitVectors([](Vector& vector) { vector.attempts.due = 0.0; });

    nextDue = 0.0;
}

void ImageLibrary::requestRaster(const std::string& path, const std::shared_ptr<Vector>& vector, int step) {
    if (!vector->pending.insert(step).second) {
        return;
    }

    // clang-format off
    jobs.run([image = vector->image, step] {
        return image.rasterize(getStepScale(step));
    }, [this, path, step, held = std::weak_ptr(vector)](core::Result<graphics::Image> result) {
        const std::shared_ptr<Vector> kept = held.lock();
        if (kept == nullptr) {
            return;
        }

        Vector& entry = *kept;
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

    // clang-format off
    visitVectors([&bytes](const Vector& vector) {
        for (const auto& [step, raster] : vector.rasters) {
            bytes += raster.texture.getResource()->getBytes();
        }
    });
    // clang-format on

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

    // clang-format off
    visitVectors([this, &bytes](Vector& vector) {
        for (auto& [step, raster] : vector.rasters) {
            if (isSpare(raster.texture)) {
                spares.push_back({.frame = raster.frame, .bytes = raster.texture.getResource()->getBytes(), .texture = &raster.texture});
                bytes += spares.back().bytes;
            }
        }
    });
    // clang-format on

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

    // clang-format off
    visitVectors([](Vector& vector) {
        std::erase_if(vector.rasters, [](const auto& entry) { return !entry.second.texture.isValid(); });
    });
    // clang-format on
}

} // namespace haylen::ui
