#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::core {
class JobSystem;
} // namespace haylen::core

namespace haylen::graphics3d {

// Draws a panorama of a world through captures of views that each see a part of every direction around a camera, and resamples their images into the layout of the panorama on the task pool. One eye takes the six faces of a cube from the camera. Each eye of a stereo camera takes slices around the horizon, each drawn from the eye on its side of the middle of the slice, and shares the faces straight up and straight down from the camera.
class PanoramaCapture3D final {
  public:
    static void start(Renderer3D& renderer, core::JobSystem& jobs, std::shared_ptr<RenderWorld3D> world, const Camera3D& camera, const Renderer3D::PanoramaOptions& options, Renderer3D::CaptureCallback done, core::Lifetime owner);

  private:
    // The latitudes in radians, 55 and 65 degrees, where the slices of a stereo panorama start to blend into the faces straight up and down and where those faces take over.
    static constexpr float kBlendStart = 0.95993109F;
    static constexpr float kBlendEnd = 1.1344640F;

    // The steps of the table that encodes linear light with the curve of sRGB.
    static constexpr std::size_t kEncodeSteps = 65536;

    // A view of the panorama: its turn and the inverse of it and its offset in the axes of the camera, its size in pixels, its focal length in pixels, the pixels of one unit of the tangent of an angle away from its middle, and the image that its capture drew.
    struct Part {
        math::Quat rotation{};
        math::Quat inverse{};
        math::Vec3 offset{};
        int width = 1;
        int height = 1;
        float focal = 1.0F;
        graphics::Image image{};
    };

    // A panorama that draws: its options, whether it has two eyes and which eye takes the upper half, whether its images hold colors with the curve of sRGB and the tables that decode and encode them, its views, the count of those drawn and of the tiles that drew them, whether a capture failed, what it changes and the callback that takes the image.
    struct Job {
        Renderer3D::PanoramaOptions options;
        bool stereo = false;
        bool swapEyes = false;
        bool encodes = true;
        std::array<float, 256> decode{};
        std::vector<std::uint8_t> encode;
        std::vector<Part> parts;
        std::size_t drawn = 0;
        int tiles = 0;
        bool failed = false;
        std::vector<std::string> changes;
        Renderer3D::CaptureCallback done;
    };

    using Color = std::array<float, 4>;

    static void checkOptions(const Camera3D& camera, const Renderer3D::PanoramaOptions& options);
    static void planParts(Job& job, float separation);
    [[nodiscard]] static Part makePart(math::Vec3 forward, math::Vec3 up, math::Vec3 offset, int width, int height, float focal);
    [[nodiscard]] static Camera3D makeCamera(const Camera3D& camera, const Part& part);
    static void describe(Job& job, const Camera3D& camera);
    static void fillTables(Job& job);
    static void takePart(const std::shared_ptr<Job>& job, core::JobSystem& jobs, std::size_t index, std::optional<Renderer3D::Capture> capture, const std::string& error, const core::Lifetime& owner);
    [[nodiscard]] static graphics::Image resample(const Job& job, core::JobSystem& jobs);
    [[nodiscard]] static math::Vec3 getDirection(const Job& job, int column, int row);
    [[nodiscard]] static Color sample(const Job& job, int eye, math::Vec3 direction);
    [[nodiscard]] static Color samplePart(const Job& job, const Part& part, math::Vec3 direction);
    [[nodiscard]] static Color fetch(const Job& job, const graphics::Image& image, int x, int y);
};

} // namespace haylen::graphics3d
