#include "haylen/graphics/ExternalTexture.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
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

// The producer fills its frame outside the lock, so the frame thread only ever waits for the swap of two frames.
void ExternalTexture::push(Frame& frame) {
    if (frame.width <= 0 || frame.height <= 0) {
        throw std::invalid_argument("A frame of an external texture needs a positive width and height.");
    }

    if (frame.pixels.size() != static_cast<std::size_t>(frame.width) * static_cast<std::size_t>(frame.height) * 4U) {
        throw std::invalid_argument("The pixels of a frame of an external texture must be its width by its height in RGBA8.");
    }

    const std::scoped_lock lock(mutex);
    std::swap(latest, frame);
    fresh = true;
}

bool ExternalTexture::hasNewFrame() {
    const std::scoped_lock lock(mutex);
    return fresh;
}

bool ExternalTexture::update(Device& device) {
    {
        const std::scoped_lock lock(mutex);
        if (!fresh) {
            return false;
        }

        std::swap(shown, latest);
        fresh = false;
    }

    ++frameCount;

    if (!texture.isValid()) {
        createTexture(device);
    } else if (texture.getWidth() != shown.width || texture.getHeight() != shown.height) {
        device.replaceTexture(texture, Image(shown.width, shown.height, shown.pixels));
    } else {
        device.updateTexture(texture, shown.pixels);
    }

    frameReceived.emit(shown.timestamp);
    return true;
}

const Texture& ExternalTexture::getTexture(Device& device) {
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

void ExternalTexture::detach() {
    texture = {};
    frameReceived.clear();
}

} // namespace haylen::graphics
