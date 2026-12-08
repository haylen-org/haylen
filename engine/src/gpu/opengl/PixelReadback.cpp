#include "gpu/opengl/PixelReadback.hpp"

#include <span>

#include "gpu/ImageInfo.hpp"
#include "gpu/PixelConverter.hpp"

namespace haylen::gpu::opengl {

PixelReadback::PixelReadback(const std::shared_ptr<Context>& owner, Gl::Uint framebuffer, int width, int height, bool floats, Device::ReadbackLayout pixelLayout) : copy(owner, Gl::kPixelPackBuffer, ImageInfo::getRegionBytes(getReadFormat(floats), width, height)), pixels(static_cast<std::size_t>(width) * static_cast<std::size_t>(height)), readFormat(getReadFormat(floats)), layout(pixelLayout) {
    StateCache& state = owner->state;
    state.bindReadFramebuffer(framebuffer);
    owner->gl.readPixels(0, 0, width, height, Gl::kRgba, floats ? Gl::kFloat : Gl::kUnsignedByte, nullptr);
    state.bindBuffer(Gl::kPixelPackBuffer, 0);
    copy.fence(*owner, kSubject);
}

Device::PixelFormat PixelReadback::getReadFormat(bool floats) noexcept {
    return floats ? Device::PixelFormat::Rgba32Float : Device::PixelFormat::Rgba8;
}

// The rows of the copy lie one after the other without padding, so the whole copy converts as one row.
std::optional<std::vector<std::uint8_t>> PixelReadback::poll() {
    const std::optional<std::vector<std::uint8_t>> read = copy.poll(kSubject);
    if (!read) {
        return std::nullopt;
    }

    std::vector<std::uint8_t> result(pixels * PixelConverter::getPixelBytes(layout));
    PixelConverter::convertRow(readFormat, layout, std::as_bytes(std::span(*read)), result);
    return result;
}

} // namespace haylen::gpu::opengl
