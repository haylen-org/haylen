#pragma once

#include <optional>

#include "gpu/CodeCache.hpp"
#include "gpu/opengl/Gl.hpp"
#include "gpu/opengl/ProgramDeletions.hpp"
#include "gpu/opengl/StateCache.hpp"
#include "haylen/gpu/GlContext.hpp"

namespace haylen::gpu::opengl {

// The entry points of the context of a device, the state the device set in it and whether the objects the device made in it are gone, which the parts and the readbacks of the device share. The objects of a lost context go with it, also when its platform restores it, as a browser does, so the parts of the device delete none of them once the context is lost, and a readback touches nothing once its device is gone.
struct Context {
    Context() = default;
    Context(const Context&) = delete;
    Context& operator=(const Context&) = delete;

    // Whether the objects of the device are gone: the device found the context lost, or the window counted a loss of its context since the device made its objects.
    [[nodiscard]] bool isLost() const noexcept {
        return lost || (window != nullptr && window->getLossCount() != losses);
    }

    Gl gl;
    StateCache state{gl};
    ProgramDeletions deletions{gl};
    // Whether the device found the context lost, which it keeps from then on, since a reset of the GPU reports itself once.
    bool lost = false;
    // The context of the window while the device lives, and the losses that it counted when the device made its objects.
    GlContext* window = nullptr;
    int losses = 0;
    // The code of the programs that the driver linked, which a device keeps between the runs of the app.
    std::optional<CodeCache> code{};
};

} // namespace haylen::gpu::opengl
