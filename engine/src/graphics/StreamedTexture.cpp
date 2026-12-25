#include "graphics/StreamedTexture.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>

#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureResource.hpp"

namespace haylen::graphics {

std::shared_ptr<StreamedTexture> StreamedTexture::begin(const std::shared_ptr<TextureResource>& target, std::shared_ptr<const TextureStream> source) {
    target->loadedLevel = source->getStarts().back().level;
    target->width = source->getWidth();
    target->height = source->getHeight();
    target->mipLevels = source->getLevelCount();
    if (source->getDepth() > 0) {
        target->layers = source->getDepth();
    }

    auto streamed = std::make_shared<StreamedTexture>(std::move(source));
    streamed->texture = target;
    target->streamed = streamed;
    return streamed;
}

void StreamedTexture::end(TextureResource& target) noexcept {
    if (target.streamed) {
        target.streamed->texture.reset();
        target.streamed.reset();
        target.loadedLevel = 0;
    }
}

void StreamedTexture::move(TextureResource& from, const std::shared_ptr<TextureResource>& to) noexcept {
    end(*to);
    if (from.streamed) {
        to->streamed = std::move(from.streamed);
        to->streamed->texture = to;
        to->loadedLevel = from.loadedLevel;
    }
}

void StreamedTexture::noteTiles() noexcept {
    if (const std::shared_ptr<TextureResource> shown = texture.lock()) {
        ++shown->revision;
    }
}

std::optional<std::size_t> StreamedTexture::takeRequest(std::size_t wanted) noexcept {
    const float pixels = texture.lock()->askedPixels.exchange(0.0F, std::memory_order_relaxed);
    return pixels > 0.0F ? std::optional(findWanted(pixels, wanted)) : std::nullopt;
}

// A texture wants the smallest level with a texel for every pixel that it covers. It takes a larger level as soon as it needs one and a smaller one only past the margin.
std::size_t StreamedTexture::findWanted(float pixels, std::size_t wanted) const noexcept {
    const auto side = static_cast<float>(std::max(stream->getWidth(), stream->getHeight()));
    const float level = std::log2(std::max(side / pixels, 1.0F));
    const std::span<const Start> starts = stream->getStarts();
    std::size_t place = 0;
    while (place + 1 < starts.size()) {
        const float edge = static_cast<float>(starts[place + 1].level) + (place + 1 > wanted ? kMargin : 0.0F);
        if (level < edge) {
            break;
        }

        ++place;
    }

    return place;
}

std::unique_ptr<StreamedTexture::Load> StreamedTexture::makeLoad(std::size_t start) const {
    return std::make_unique<Levels>(stream, stream->getStarts()[start].level);
}

void StreamedTexture::show(Device& device, std::size_t start, Load& load) {
    show(device, static_cast<const Levels&>(load).getImage(), stream->getStarts()[start]);
}

void StreamedTexture::showSmallest(Device& device) {
    show(device, stream->getSmallLevels(), stream->getStarts().back());
}

bool StreamedTexture::restore(Device& device) {
    showSmallest(device);
    return true;
}

// The texture made for the image goes at once and leaves its image to the texture that streams, whose old image the graveyard keeps until the frame that drew it was submitted. A lost GPU device brings the levels back from the stream, so the image keeps no copy of them.
void StreamedTexture::show(Device& device, const TextureImage& levels, const Start& start) {
    const std::shared_ptr<TextureResource> shown = texture.lock();
    Texture::Options options = shown->options;
    options.keepContent = false;
    const Texture made = device.createTexture(levels, options);
    shown->image = std::move(made.getResource()->image);
    shown->tracked.setBytes(start.bytes);
    shown->loadedLevel = start.level;
    shown->emptied = false;
    ++shown->revision;
}

} // namespace haylen::graphics
