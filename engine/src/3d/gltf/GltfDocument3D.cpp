#include "haylen/3d/gltf/GltfDocument3D.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>

#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/ImageDecoders.hpp"

namespace haylen::gltf {

// The reader checks that every packet that an object names exists, so the place of a packet always reaches one.
const core::Json* GltfDocument3D::findXmpPacket(const core::Json& objectExtensions) const {
    if (!objectExtensions.is_object()) {
        return nullptr;
    }

    const auto metadata = objectExtensions.find("KHR_xmp_json_ld");
    if (metadata == objectExtensions.end() || !metadata->is_object()) {
        return nullptr;
    }

    const auto packet = metadata->find("packet");
    if (packet == metadata->end() || !packet->is_number_unsigned()) {
        return nullptr;
    }

    return &xmpPackets.at(packet->get<std::size_t>());
}

std::span<const std::uint8_t> GltfDocument3D::getImageBytes(std::size_t image) const {
    const GltfImage3D& found = images.at(image);
    return found.place ? std::span<const std::uint8_t>() : getResourceBytes(found.bufferView, found.data, "an image");
}

std::span<const std::uint8_t> GltfDocument3D::getVideoBytes(std::size_t video) const {
    const GltfVideo3D& found = videos.at(video);
    return getResourceBytes(found.bufferView, found.data, "a video");
}

std::span<const std::uint8_t> GltfDocument3D::getLightProfileBytes(std::size_t profile) const {
    const GltfLightProfile3D& found = lightProfiles.at(profile);
    return getResourceBytes(found.bufferView, found.data, "a light profile");
}

std::span<const std::uint8_t> GltfDocument3D::getAudioBytes(std::size_t clip) const {
    const GltfAudioClip3D& found = audioClips.at(clip);
    return getResourceBytes(found.bufferView, found.data, "a sound");
}

std::span<const std::uint8_t> GltfDocument3D::getViewBytes(std::size_t bufferView) const {
    return getResourceBytes(bufferView, {}, "buffer view");
}

graphics::Image GltfDocument3D::decodeImage(std::size_t image, int maxSide, const graphics::ImageDecoders& decoders) const {
    const std::string name = "image " + std::to_string(image) + " of " + file;
    return decoders.decode(getImageBytes(image), maxSide, name);
}

float GltfDocument3D::getDuration(std::size_t animation) const {
    float duration = 0.0F;
    for (const GltfAnimation3D::Sampler& sampler : animations.at(animation).samplers) {
        const GltfAccessor3D& input = accessors.at(sampler.input);
        if (!input.max.empty()) {
            duration = std::max(duration, static_cast<float>(input.max.front()));
        }
    }

    return duration;
}

std::span<const std::uint8_t> GltfDocument3D::getResourceBytes(const std::optional<std::size_t>& bufferView, std::span<const std::uint8_t> data, std::string_view what) const {
    if (!bufferView) {
        return data;
    }

    const GltfBufferView3D& view = bufferViews.at(*bufferView);
    const GltfBuffer3D& buffer = buffers.at(view.buffer);
    if (view.byteOffset > buffer.data.size() || view.byteLength > buffer.data.size() - view.byteOffset) {
        throw std::out_of_range(std::format("The buffer view of {} lies outside the bytes of its buffer.", what));
    }

    return std::span(buffer.data).subspan(static_cast<std::size_t>(view.byteOffset), static_cast<std::size_t>(view.byteLength));
}

} // namespace haylen::gltf
