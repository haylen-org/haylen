#include "gpu/opengl/Staging.hpp"

#include <span>
#include <stdexcept>

namespace haylen::gpu::opengl {

Staging::Staging(const std::shared_ptr<Context>& owner, Gl::Enum bufferTarget, std::size_t bytes, std::size_t pitch) : context(owner), target(bufferTarget), size(bytes), rowPitch(pitch) {
    owner->gl.genBuffers(1, &buffer);
    owner->state.bindBuffer(target, buffer);
    owner->gl.bufferData(target, static_cast<Gl::SizeiPtr>(size), nullptr, Gl::kStreamRead);
}

Staging::~Staging() {
    if (const std::shared_ptr<Context> owner = context.lock()) {
        release(*owner);
    }
}

void Staging::release(Context& owner) noexcept {
    if (owner.isLost()) {
        sync = nullptr;
        buffer = 0;
        return;
    }

    if (sync != nullptr) {
        owner.gl.deleteSync(sync);
        sync = nullptr;
    }

    if (buffer != 0) {
        owner.gl.deleteBuffers(1, &buffer);
        owner.state.forgetBuffer(buffer);
        buffer = 0;
    }
}

void Staging::fence(Context& owner) {
    sync = owner.gl.fenceSync(Gl::kSyncGpuCommandsComplete, 0);
    owner.gl.flush();

    if (sync == nullptr) {
        throw std::runtime_error("The OpenGL context could not fence the copy of a readback.");
    }
}

MappedReadback::Staging::Status Staging::map(MappedReadback::Mapping& mapping) {
    const std::shared_ptr<Context> owner = context.lock();
    if (owner == nullptr || sync == nullptr || owner->isLost()) {
        return Status::Failed;
    }

    Gl::Int status = 0;
    owner->gl.getSynciv(sync, Gl::kSyncStatus, 1, nullptr, &status);
    if (static_cast<Gl::Enum>(status) != Gl::kSignaled) {
        return Status::Copying;
    }

    if (!copyOut(*owner, mapping)) {
        release(*owner);
        return Status::Failed;
    }

    return Status::Mapped;
}

bool Staging::copyOut(Context& owner, MappedReadback::Mapping& mapping) {
    Gl& gl = owner.gl;
    owner.state.bindBuffer(target, buffer);

    if (gl.getBufferSubData != nullptr) {
        copied.resize(size);
        gl.getBufferSubData(target, 0, static_cast<Gl::SizeiPtr>(size), copied.data());
        owner.state.bindBuffer(target, 0);
        mapping = {.bytes = copied, .rowPitch = rowPitch};
        return true;
    }

    const void* memory = gl.mapBufferRange(target, 0, static_cast<Gl::SizeiPtr>(size), Gl::kMapReadBit);
    if (memory == nullptr) {
        owner.state.bindBuffer(target, 0);
        return false;
    }

    mapped = true;
    mapping = {.bytes = std::span<const std::byte>(static_cast<const std::byte*>(memory), size), .rowPitch = rowPitch};
    return true;
}

void Staging::unmap() noexcept {
    const std::shared_ptr<Context> owner = context.lock();
    if (owner == nullptr) {
        return;
    }

    if (mapped) {
        owner->gl.unmapBuffer(target);
        owner->state.bindBuffer(target, 0);
        mapped = false;
    }

    release(*owner);
}

} // namespace haylen::gpu::opengl
