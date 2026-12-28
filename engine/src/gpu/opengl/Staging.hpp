#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "gpu/MappedReadback.hpp"
#include "gpu/opengl/Context.hpp"

namespace haylen::gpu::opengl {

// A buffer that a copy of the GPU fills behind a fence, which the readbacks of render targets and of buffers copy into. Mapping reads the status of the fence without blocking, which WebGL2 allows on the main thread, and hands the bytes over once the GPU passed it, by mapping the buffer on OpenGL ES, which reads buffers back only that way, and with `glGetBufferSubData` on OpenGL and WebGL2. A lost context may never signal the fence, so a copy fails once its device found the context lost.
class Staging final : public MappedReadback::Staging {
  public:
    // The target that the buffer takes the copy through, the use of its bytes, and its size with the distance between the rows of the copy, both in bytes.
    struct Description {
        Gl::Enum target = 0;
        Gl::Enum usage = Gl::kStreamRead;
        std::size_t size = 0;
        std::size_t rowPitch = 0;
    };

    // Takes over the buffer of the name and gives it its size on its target, where it stays bound for the copy that fills it.
    Staging(const std::shared_ptr<Context>& owner, Gl::Uint name, const Description& description);
    ~Staging() override;

    [[nodiscard]] Gl::Uint getName() const noexcept {
        return buffer;
    }

    // Fences the copy that the context queued into the buffer and sends it to the GPU. Throws `std::runtime_error` when the context cannot fence it.
    void fence(Context& owner);

    [[nodiscard]] Status map(MappedReadback::Mapping& mapping) override;
    void unmap() noexcept override;

  private:
    // Points the mapping at the bytes of the buffer, and answers false when the context could not hand them over.
    [[nodiscard]] bool copyOut(Context& owner, MappedReadback::Mapping& mapping);
    void release(Context& owner) noexcept;

    std::weak_ptr<Context> context;
    Gl::Enum target = Gl::kCopyWriteBuffer;
    Gl::Uint buffer = 0;
    Gl::Sync sync = nullptr;
    std::size_t size = 0;
    std::size_t rowPitch = 0;
    // The bytes that `glGetBufferSubData` copied out, or whether the buffer is mapped where the context reads buffers only through a mapping.
    std::vector<std::byte> copied;
    bool mapped = false;
};

} // namespace haylen::gpu::opengl
