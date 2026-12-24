#include "text/GlyphAtlas.hpp"

#include <algorithm>
#include <cstddef>
#include <stdexcept>
#include <utility>

#include "haylen/core/Result.hpp"
#include "text/GlyphFields.hpp"

namespace haylen::text {

GlyphAtlas::GlyphAtlas(graphics::Device& graphicsDevice, std::shared_ptr<const FontFile> fontFile, float pixelScale, int spreadPixels, int size, std::weak_ptr<GlyphFields> glyphFields) : device(graphicsDevice), file(std::move(fontFile)), scale(pixelScale), spread(spreadPixels), fields(std::move(glyphFields)), pixels(static_cast<std::size_t>(size) * static_cast<std::size_t>(size), 0), width(size), height(size) {
    texture = device.createDynamicDistanceTexture(width, height, pixels, {.filter = graphics::Texture::Filter::Linear});
    device.follow({.refill = [this] { refill(); }}, lifetime.getLifetime());
    if (const std::shared_ptr<GlyphFields> maker = fields.lock()) {
        maker->add(*this);
    }
}

GlyphAtlas::~GlyphAtlas() {
    if (const std::shared_ptr<GlyphFields> maker = fields.lock()) {
        maker->remove(*this);
    }
}

// A glyph that fits neither the current shelf nor a new one doubles the atlas, and every glyph keeps a pixel of padding on each side.
graphics::Device::Region GlyphAtlas::add(std::uint32_t glyph, const DistanceField& box) {
    const int largest = device.getMaxTextureSize() - 2;
    if (box.width > largest || box.height > largest) {
        throw std::runtime_error("The glyph is larger than the largest font atlas the device can hold.");
    }

    while (cursorX + box.width + 1 > width || cursorY + box.height + 1 > height) {
        const bool nextShelfFits = cursorX > 1 && box.width + 2 <= width && cursorY + rowHeight + box.height + 2 <= height;
        if (cursorX + box.width + 1 > width && nextShelfFits) {
            cursorX = 1;
            cursorY += rowHeight + 1;
            rowHeight = 0;
            continue;
        }

        grow();
    }

    const graphics::Device::Region region{cursorX, cursorY, box.width, box.height};
    waiting.push_back({.glyph = glyph, .box = box, .region = region});
    cursorX += box.width + 1;
    rowHeight = std::max(rowHeight, box.height);
    return region;
}

// Doubling the shorter side keeps the atlas square or twice as wide as tall, and existing glyphs keep their pixel positions.
void GlyphAtlas::grow() {
    const bool wider = width <= height;
    const int nextWidth = wider ? width * 2 : width;
    const int nextHeight = wider ? height : height * 2;
    if (std::max(nextWidth, nextHeight) > device.getMaxTextureSize()) {
        throw std::runtime_error("The font atlas exceeded the maximum texture size.");
    }

    // The draws of the frame before the growth keep the texture that they were measured on, so its glyphs take their pictures now.
    if (std::ranges::any_of(waiting, [](const Waiting& entry) { return entry.drawn && entry.image == Image::None; })) {
        if (const std::shared_ptr<GlyphFields> maker = fields.lock()) {
            maker->fill(*this);
            upload();
        }
    }

    std::vector<std::uint16_t> grown(static_cast<std::size_t>(nextWidth) * static_cast<std::size_t>(nextHeight), 0);
    for (int row = 0; row < height; ++row) {
        std::copy_n(pixels.begin() + static_cast<std::ptrdiff_t>(row * width), width, grown.begin() + static_cast<std::ptrdiff_t>(row * nextWidth));
    }

    pixels = std::move(grown);
    width = nextWidth;
    height = nextHeight;
    changed = graphics::Device::Region{0, 0, width, height};
}

void GlyphAtlas::sync() {
    if (fields.expired()) {
        build();
    }

    for (Waiting& entry : waiting) {
        entry.drawn = true;
    }

    upload();
}

void GlyphAtlas::build() {
    for (const Waiting& entry : waiting) {
        DistanceField::write(*file, entry.glyph, scale, spread, entry.box, getPixels(entry), width);
        markChanged(entry.region);
    }

    waiting.clear();
}

void GlyphAtlas::hurry(std::uint32_t glyph) noexcept {
    if (const auto found = std::ranges::find(waiting, glyph, &Waiting::glyph); found != waiting.end()) {
        found->urgent = true;
    }
}

void GlyphAtlas::finish() {
    if (std::ranges::none_of(waiting, &Waiting::urgent)) {
        return;
    }

    if (const std::shared_ptr<GlyphFields> maker = fields.lock()) {
        maker->finish(*this);
        upload();
    }
}

// The exact field takes the pixels of the first picture, so nothing that draws the glyph moves. A glyph that an image needed at once has it already.
void GlyphAtlas::receive(std::uint32_t glyph, const core::Result<DistanceField>& built) {
    const auto found = std::ranges::find(waiting, glyph, &Waiting::glyph);
    if (found == waiting.end()) {
        return;
    }

    if (!built.isOk()) {
        waiting.erase(found);
        throw std::runtime_error("A glyph of a font could not be drawn: " + built.getFailure().message);
    }

    const std::span<std::uint16_t> place = getPixels(*found);
    const auto across = static_cast<std::ptrdiff_t>(found->region.width);
    for (std::ptrdiff_t row = 0; row < found->region.height; ++row) {
        std::copy_n(built.getValue().distances.begin() + (row * across), across, place.begin() + (row * static_cast<std::ptrdiff_t>(width)));
    }

    markChanged(found->region);
    waiting.erase(found);
}

std::span<std::uint16_t> GlyphAtlas::getPixels(const Waiting& entry) noexcept {
    return std::span(pixels).subspan((static_cast<std::size_t>(entry.region.y) * static_cast<std::size_t>(width)) + static_cast<std::size_t>(entry.region.x));
}

void GlyphAtlas::markChanged(graphics::Device::Region region) noexcept {
    changed = changed ? changed->merged(region) : region;
}

// The atlas changes in place, so the glyphs that the draws of a frame add upload once, as the smallest region that holds them, while a grown atlas becomes a new texture.
void GlyphAtlas::upload() {
    if (!changed) {
        return;
    }

    if (texture.getWidth() == width && texture.getHeight() == height) {
        device.updateTexture(texture, std::span(reinterpret_cast<const std::uint8_t*>(pixels.data()), pixels.size() * sizeof(std::uint16_t)), *changed);
    } else {
        texture = device.createDynamicDistanceTexture(width, height, pixels, {.filter = graphics::Texture::Filter::Linear});
    }

    changed.reset();
}

void GlyphAtlas::refill() {
    changed = graphics::Device::Region{0, 0, width, height};
    upload();
}

} // namespace haylen::text
