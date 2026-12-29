#include "gpu/opengl/ProgramDeletions.hpp"

#include <algorithm>

namespace haylen::gpu::opengl {

void ProgramDeletions::expect() {
    ++expected;
    const std::size_t needed = waiting.size() + expected;
    if (needed > waiting.capacity()) {
        waiting.reserve(std::max(needed, waiting.capacity() * 2));
    }
}

void ProgramDeletions::remove(Gl::Uint program, bool finished) noexcept {
    --expected;
    if (!waitsForLink || finished || isLinked(program)) {
        gl.deleteProgram(program);
        return;
    }

    waiting.push_back(program);
}

void ProgramDeletions::collect() noexcept {
    // clang-format off
    std::erase_if(waiting, [this](Gl::Uint program) {
        if (!isLinked(program)) {
            return false;
        }

        gl.deleteProgram(program);
        return true;
    });
    // clang-format on
}

bool ProgramDeletions::isLinked(Gl::Uint program) const noexcept {
    Gl::Int completed = 0;
    gl.getProgramiv(program, Gl::kCompletionStatus, &completed);
    return completed != 0;
}

} // namespace haylen::gpu::opengl
