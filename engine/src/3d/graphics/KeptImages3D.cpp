#include "3d/graphics/KeptImages3D.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>

#include "haylen/graphics/Device.hpp"

namespace haylen::graphics3d {

void KeptImages3D::startFrame() noexcept {
    ++frame;
    std::erase_if(entries, [this](const Entry& entry) { return entry.frame + EffectImages3D::kKeptFrames < frame; });
}

const KeptImages3D::Entry& KeptImages3D::take(graphics::Device& device, const EffectImages3D::Owner& owner, std::string_view name, const EffectImages3D::Shape& shape, std::size_t count) {
    Entry* found = find(owner, name);
    if (found != nullptr && found->frame == frame && (found->count != count || found->shape != shape)) {
        throw std::invalid_argument(std::format("The effect \"{}\" of 3D views asks for its image \"{}\" twice in one frame with another size, format, count of eyes or kind. Ask for each image in one way, and give a second image a name of its own.", owner.name, name));
    }

    Entry& entry = found != nullptr ? *found : entries.emplace_back(Entry{.kind = owner.kind, .effect = std::string(owner.name), .place = owner.place, .name = std::string(name)});
    if (entry.count != count || entry.shape != shape) {
        make(device, entry, shape, count);
        entry.filled = false;
    } else if (entry.frame != frame || entry.held) {
        const bool held = entry.held && entry.frame == frame;
        entry.filled = held || (owner.continues && entry.frame + 1 == frame);
        entry.current = count > 1 ? entry.current ^ 1U : 0;
    }

    entry.frame = frame;
    entry.held = false;
    return entry;
}

const KeptImages3D::Entry* KeptImages3D::hold(const EffectImages3D::Owner& owner, std::string_view name, const EffectImages3D::Shape& shape) noexcept {
    Entry* found = find(owner, name);
    if (found == nullptr || found->shape != shape || !owner.continues || found->frame + 1 != frame) {
        return nullptr;
    }

    found->frame = frame;
    found->held = true;
    return found;
}

KeptImages3D::Entry* KeptImages3D::find(const EffectImages3D::Owner& owner, std::string_view name) noexcept {
    const auto found = std::ranges::find_if(entries, [&owner, name](const Entry& entry) { return entry.kind == owner.kind && entry.place == owner.place && entry.name == name && entry.effect == owner.name; });
    return found != entries.end() ? &*found : nullptr;
}

void KeptImages3D::make(graphics::Device& device, Entry& entry, const EffectImages3D::Shape& shape, std::size_t count) {
    const std::string label = std::format("haylen-{}-{}", entry.effect, entry.name);
    const gpu::Device::TextureType type = shape.eyes > 1 ? gpu::Device::TextureType::Array : gpu::Device::TextureType::Flat;
    entry.images = {};
    entry.count = 0;
    for (std::size_t index = 0; index < count; ++index) {
        entry.images[index] = device.makeImage({.type = type, .width = shape.width, .height = shape.height, .layers = shape.eyes, .format = shape.format, .kind = gpu::Device::ImageKind::RenderTarget, .label = label});
    }

    entry.shape = shape;
    entry.count = count;
    entry.current = 0;
}

} // namespace haylen::graphics3d
