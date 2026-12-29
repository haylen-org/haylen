#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

#include "gpu/opengl/Context.hpp"
#include "haylen/gpu/Device.hpp"

namespace haylen::gpu::opengl {

// The framebuffer objects of the attachment sets that passes draw into and resolves copy into, made the first time a set comes and kept until one of its images is destroyed.
class FramebufferCache final {
  public:
    // An image attached at a mip level and a layer, or at the layers of an array texture from that layer for each of several views. The target is the one its texture binds to, or `Gl::kRenderbuffer` for a multisampled image.
    struct Attachment {
        std::uint64_t image = 0;
        Gl::Uint name = 0;
        Gl::Enum target = Gl::kTexture2d;
        int mipLevel = 0;
        int layer = 0;
        int views = 1;

        friend bool operator==(const Attachment&, const Attachment&) = default;
    };

    struct Key {
        std::array<Attachment, Device::kMaxColorTargets> colors{};
        std::size_t colorCount = 0;
        Attachment depthStencil{};
        bool stencil = false;

        friend bool operator==(const Key&, const Key&) = default;
    };

    explicit FramebufferCache(Context& owner) noexcept : context(owner), gl(owner.gl), state(owner.state) {}
    FramebufferCache(const FramebufferCache&) = delete;
    FramebufferCache& operator=(const FramebufferCache&) = delete;
    ~FramebufferCache();

    // The framebuffer of the attachments, made and checked when it is new. It throws `std::runtime_error` when OpenGL cannot draw into the set.
    [[nodiscard]] Gl::Uint get(const Key& key, std::string_view label);

    // Whether a framebuffer takes the layers of an array texture for the views, since a driver may name the extension of passes of several views and attach nothing, such as the translator of the Android emulator.
    [[nodiscard]] bool takesViews(int views);

    // Deletes the framebuffers that hold the image.
    void forgetImage(std::uint64_t image);

  private:
    struct Entry {
        Key key;
        Gl::Uint framebuffer = 0;
    };

    void attach(Gl::Enum point, const Attachment& attachment);
    [[nodiscard]] Gl::Uint make(const Key& key, std::string_view label);

    const Context& context;
    Gl& gl;
    StateCache& state;
    std::vector<Entry> entries;
};

} // namespace haylen::gpu::opengl
