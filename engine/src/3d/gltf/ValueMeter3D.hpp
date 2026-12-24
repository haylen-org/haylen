#pragma once

#include <algorithm>
#include <cstdint>

#include "3d/gltf/Diagnostics3D.hpp"
#include "haylen/3d/gltf/GltfLimits3D.hpp"

namespace haylen::gltf {

// Counts the bytes of the values that a read decodes and checks against `GltfLimits3D::maxValueBytes`, since a few bytes of a file can name accessors and compressed data of any number of values.
class ValueMeter3D final {
  public:
    ValueMeter3D(const GltfLimits3D& limits, const Diagnostics3D& documentDiagnostics) noexcept : most(limits.maxValueBytes), diagnostics(documentDiagnostics) {}

    [[nodiscard]] std::uint64_t getRoom() const noexcept {
        return most - taken;
    }

    // Counts `count` values of `size` bytes, before the read makes room for them or walks them.
    void take(std::uint64_t count, std::uint64_t size = 1) {
        if (count > getRoom() / std::max<std::uint64_t>(size, 1)) {
            exceed();
        }

        taken += count * size;
    }

    [[noreturn]] void exceed() const {
        diagnostics.exceed("maxValueBytes", most, "gives too many bytes of values in its accessors and its compressed data");
    }

  private:
    std::uint64_t most;
    std::uint64_t taken = 0;
    const Diagnostics3D& diagnostics;
};

} // namespace haylen::gltf
