#pragma once

#include <cstddef>
#include <vector>

#include "gpu/opengl/Gl.hpp"

namespace haylen::gpu::opengl {

// Deletes the programs of a context. A browser that reports an error for a program that goes while its driver still links it, as `DriverIssues` tells, keeps such a program here until the driver is done, which nothing waits for. What the driver has not finished when the device ends goes with the context of the page.
class ProgramDeletions final {
  public:
    explicit ProgramDeletions(Gl& functions) : gl(functions) {}
    ProgramDeletions(const ProgramDeletions&) = delete;
    ProgramDeletions& operator=(const ProgramDeletions&) = delete;

    void setWaitsForLink(bool value) noexcept {
        waitsForLink = value;
    }

    // Keeps room for a program that the context made, so its deletion allocates nothing.
    void expect();

    // Deletes a program that `expect` counted, at once when the device already read its link or the driver is done with it.
    void remove(Gl::Uint program, bool finished) noexcept;

    // Deletes the programs whose driver finished since the last frame.
    void collect() noexcept;

  private:
    [[nodiscard]] bool isLinked(Gl::Uint program) const noexcept;

    Gl& gl;
    bool waitsForLink = false;
    std::size_t expected = 0;
    std::vector<Gl::Uint> waiting;
};

} // namespace haylen::gpu::opengl
