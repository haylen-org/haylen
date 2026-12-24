#include "haylen/graphics/ExternalTexture.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::graphics {

const Texture::Options ExternalTexture::kTextureOptions{.filter = Texture::Filter::Linear};

ExternalTexture::ExternalTexture(int width, int height) {
    if (width < 0 || height < 0) {
        throw std::invalid_argument("An external texture cannot open with a negative size.");
    }

    shown.width = width;
    shown.height = height;
}

ExternalTexture::ExternalTexture(Texture target) : texture(std::move(target)) {
    const std::shared_ptr<TextureResource>& resource = texture.getResource();
    if (!resource || !resource->isDynamic() || resource->getType() != gpu::Device::TextureType::Flat || resource->isView()) {
        throw std::invalid_argument("A video shows only in a flat texture whose pixels change in place, and not in a view of another texture. Make the texture with the option \"dynamic\".");
    }

    shown.width = texture.getWidth();
    shown.height = texture.getHeight();
}

ExternalTexture::~ExternalTexture() {
    release(latestBuffer.frame);
}

// The producer fills its frame outside the lock, so the frame thread only ever waits for the swap of two frames.
void ExternalTexture::push(Frame& frame) {
    if (frame.width <= 0 || frame.height <= 0) {
        throw std::invalid_argument("A frame of an external texture needs a positive width and height.");
    }

    if (frame.pixels.size() != static_cast<std::size_t>(frame.width) * static_cast<std::size_t>(frame.height) * 4U) {
        throw std::invalid_argument("The pixels of a frame of an external texture must be its width by its height in RGBA8.");
    }

    BufferFrame dropped;
    {
        const std::scoped_lock lock(mutex);
        std::swap(latest, frame);
        if (fresh == Arrival::Buffer) {
            dropped = std::move(latestBuffer);
        }

        fresh = Arrival::Pixels;
    }

    release(dropped.frame);
}

// The check of the kind runs once an engine told which kinds its graphics API imports, and a frame that replaces one the app never received hands that one back to its producer at once.
void ExternalTexture::push(BufferFrame&& frame) {
    if (frame.frame.width <= 0 || frame.frame.height <= 0) {
        release(frame.frame);
        throw std::invalid_argument("A frame of an external texture needs a positive width and height.");
    }

    const std::uint32_t known = imports.load();
    const std::uint32_t kind = 1U << static_cast<unsigned>(frame.frame.kind);
    const std::uint32_t format = 1U << (static_cast<unsigned>(frame.frame.format) + kFormatShift);
    if ((known & kImportsKnown) != 0 && (known & kind) == 0) {
        release(frame.frame);
        throw std::invalid_argument(Device::getFrameRefusal(api.load(), frame.frame.kind));
    }

    if ((known & kImportsKnown) != 0 && (known & format) == 0) {
        release(frame.frame);
        throw std::invalid_argument(Device::getFrameRefusal(api.load(), frame.frame.format));
    }

    BufferFrame dropped;
    {
        const std::scoped_lock lock(mutex);
        if (fresh == Arrival::Buffer) {
            dropped = std::move(latestBuffer);
        }

        latestBuffer = std::move(frame);
        fresh = Arrival::Buffer;
    }

    release(dropped.frame);
}

bool ExternalTexture::importsFrames(gpu::FrameKind kind, gpu::FrameFormat format) const noexcept {
    const std::uint32_t known = imports.load();
    const std::uint32_t needed = kImportsKnown | (1U << static_cast<unsigned>(kind)) | (1U << (static_cast<unsigned>(format) + kFormatShift));
    return (known & needed) == needed;
}

bool ExternalTexture::hasNewFrame() {
    const std::scoped_lock lock(mutex);
    return fresh != Arrival::None;
}

bool ExternalTexture::update(Device& device) {
    learnImports(device);

    BufferFrame arriving;
    Arrival arrival = Arrival::None;
    {
        const std::scoped_lock lock(mutex);
        arrival = std::exchange(fresh, Arrival::None);
        if (arrival == Arrival::Pixels) {
            std::swap(shown, latest);
        } else if (arrival == Arrival::Buffer) {
            arriving = std::move(latestBuffer);
        }
    }

    if (arrival == Arrival::None) {
        return false;
    }

    ++frameCount;
    if (arrival == Arrival::Pixels) {
        ++copiedFrameCount;
    }

    if (arrival == Arrival::Buffer) {
        showBuffer(device, std::move(arriving));
    } else if (!texture.isValid()) {
        createTexture(device);
    } else if (texture.getResource()->isFrame() || texture.getWidth() != shown.width || texture.getHeight() != shown.height) {
        device.replaceTexture(texture, Image(shown.width, shown.height, shown.pixels));
    } else {
        device.updateTexture(texture, shown.pixels);
    }

    frameReceived.emit(shown.timestamp);
    return true;
}

// The texture exists before the frame shows in it, so the handles that draw it stay the same whatever the producer pushes.
void ExternalTexture::showBuffer(Device& device, BufferFrame&& arriving) {
    if (!texture.isValid()) {
        texture = device.createDynamicTexture(std::max(shown.width, 1), std::max(shown.height, 1), math::Color::transparent(), kTextureOptions);
    }

    shown.width = arriving.frame.width;
    shown.height = arriving.frame.height;
    shown.timestamp = arriving.timestamp;

    // The pixels of an older frame would come back in the texture of the next engine, at the size of this one.
    shown.pixels.clear();
    device.replaceTexture(texture, std::move(arriving.frame));
}

void ExternalTexture::learnImports(Device& device) {
    const gpu::Device& gpu = device.getGpu();
    api.store(gpu.getApi());
    const gpu::Device::Capabilities& capabilities = gpu.getCapabilities();
    imports.store(capabilities.frameImports | (static_cast<std::uint32_t>(Device::getFrameFormats(capabilities)) << kFormatShift) | kImportsKnown);
}

void ExternalTexture::release(gpu::Device::ExternalFrame& frame) noexcept {
    if (frame.release.isEmpty()) {
        return;
    }

    core::InplaceFunction<void()> ending = std::move(frame.release);
    ending();
}

const Texture& ExternalTexture::getTexture(Device& device) {
    learnImports(device);
    if (!texture.isValid()) {
        createTexture(device);
    }

    return texture;
}

void ExternalTexture::createTexture(Device& device) {
    if (shown.pixels.empty()) {
        texture = device.createDynamicTexture(std::max(shown.width, 1), std::max(shown.height, 1), math::Color::transparent(), kTextureOptions);
        return;
    }

    texture = device.createDynamicTexture(Image(shown.width, shown.height, shown.pixels), kTextureOptions);
}

void ExternalTexture::refill(Device& device) {
    if (texture.isValid() && !texture.getResource()->isFrame() && !shown.pixels.empty()) {
        device.updateTexture(texture, shown.pixels);
    }
}

void ExternalTexture::detach() {
    imports.store(0);
    texture = {};
    frameReceived.clear();
}

} // namespace haylen::graphics
