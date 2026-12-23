#pragma once

#include <array>
#include <cstdint>
#include <string>

#include "haylen/core/EnumTable.hpp"

namespace haylen::graphics3d {

// How a view follows paths of light through its world in place of drawing its surfaces, which gives the soft shadows, the light between surfaces and the reflections of the real world in an image that starts with noise and gets clean while nothing changes.
struct PathTracing3D {
    // What the image of a view waits for: the scene in the memory of the GPU, more samples, or nothing, since it holds every sample. `Unsupported` is a view that the device or its camera cannot trace.
    enum class State : std::uint8_t {
        Preparing,
        Tracing,
        Done,
        Unsupported,
    };

    // How far the image of a view is: the samples that every pixel holds, out of how many, and for a view that cannot trace, the sentence that says why.
    struct Progress {
        State state = State::Preparing;
        int samples = 0;
        int total = 0;
        std::string reason{};
    };

    static constexpr int kMaxSamples = 65536;
    static constexpr int kMaxBounces = 32;

    // The paths that each pixel follows until the image is done, and the most surfaces that light bounces off on its way to the camera.
    int samples = 512;
    int bounces = 8;

    // Whether the finished image takes the noise that its samples left out, by the normals, the distances and the colors of its surfaces.
    bool denoise = true;

    // The seconds that a frame may take while the image gathers its samples, so the app goes on answering.
    float frameTime = 1.0F / 30.0F;

    // Throws `std::invalid_argument` for samples or bounces outside 1 to their most, or a frame time that is not a finite number above 0.
    void check() const;

    friend bool operator==(const PathTracing3D&, const PathTracing3D&) = default;
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::PathTracing3D::State> : EnumTable<haylen::graphics3d::PathTracing3D::State> {
    static constexpr std::array<Entry, 4> kNames{{{"preparing", Value::Preparing}, {"tracing", Value::Tracing}, {"done", Value::Done}, {"unsupported", Value::Unsupported}}};
};

} // namespace haylen::core
