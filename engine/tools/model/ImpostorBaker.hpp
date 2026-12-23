#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Vec3.hpp"
#include "model/ImpostorFile.hpp"
#include "model/ImpostorRasterizer.hpp"
#include "model/ModelSurfaces.hpp"

namespace haylen::tools::model {

// Bakes a glTF file of an app into its impostor, a GLB file of its content that shows the model from every side on two triangles, which an app loads as a model like any other and shows for the copies that stand far from the camera.
class ImpostorBaker final {
  public:
    // The views along each side of their square grid, the pixels along each side of a view, and whether the views look from above the horizon alone. The type `ImpostorBake` of the type registry describes them with their ranges, which `haylen app bake impostors` checks.
    struct Options {
        std::size_t views = 12;
        std::size_t viewSize = 128;
        bool hemisphere = false;

        static void describe(core::TypeBuilder<Options>& type);
    };

    // What to bake: the app folder, the model and the output in its content, and the node to bake or none for the whole model.
    struct Request {
        std::filesystem::path app{};
        std::string model{};
        std::string output{};
        std::string node{};
        Options options{};
    };

    struct Result {
        std::size_t triangles = 0;
        std::size_t views = 0;
        std::size_t imageSize = 0;
        std::size_t bytes = 0;
    };

    // Throws `std::invalid_argument` for an output that is no GLB file, for views whose images pass the longest side of an image and for a model without a mesh to show.
    [[nodiscard]] static Result bake(const Request& request);

  private:
    // The bytes of the images that the threads of a bake write, each its own views, where the images that a model does without are empty.
    struct Canvas {
        std::span<std::uint8_t> colors;
        std::span<std::uint8_t> normals;
        std::span<std::uint8_t> surfaces{};
        std::span<std::uint8_t> emissions{};
    };

    [[nodiscard]] static ImpostorFile::Content drawViews(const ModelSurfaces& model, const Options& options);

    // Writes the pixels of a view into the images at its place in the grid.
    static void placeView(const Canvas& canvas, const Options& options, float emissionStrength, std::span<const ImpostorRasterizer::Pixel> pixels, std::size_t view);
    static void writePixel(std::span<std::uint8_t> bytes, std::size_t place, math::Vec3 values, float alpha);

    // Light in the curve of sRGB, which an image of colors holds.
    [[nodiscard]] static math::Vec3 encodeLight(math::Vec3 light) noexcept;

    // Returns the path of the output in the content of the app, whose folders it makes.
    [[nodiscard]] static std::filesystem::path placeOutput(const Request& request);
};

} // namespace haylen::tools::model
