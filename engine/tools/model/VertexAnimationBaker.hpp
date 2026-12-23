#pragma once

#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/TypeBuilder.hpp"

namespace haylen::tools::model {

// Bakes the clips of a glTF file of an app into a `.vertexanimation` file of its content, which an app loads as the asset `vertexAnimation3d` and shows thousands of times without a skeleton. It never decodes an image, since the materials stay in the model. Throws `std::invalid_argument` with a sentence that names the file for an output of another form, and as the glTF reader and `graphics3d::VertexAnimationBaker3D::bake` do.
class VertexAnimationBaker final {
  public:
    // The frames for each second of every clip, the levels of detail of the mesh besides its whole form, and whether the tangents bake for a surface that reads normal maps. The type `VertexAnimationBake` of the type registry describes them.
    struct Options {
        float framesPerSecond = 30.0F;
        std::size_t levels = 0;
        bool tangents = false;

        static void describe(core::TypeBuilder<Options>& type);
    };

    // What to bake: the app folder, the model and the output in its content, the node to bake or none for the whole model, the clips by name or none for every clip, and the clips that hold their last frame instead of looping.
    struct Request {
        std::filesystem::path app{};
        std::string model{};
        std::string output{};
        std::string node{};
        std::vector<std::string> clips{};
        std::vector<std::string> heldClips{};
        Options options{};
    };

    // A clip that the baker wrote.
    struct Clip {
        std::string name{};
        std::size_t frames = 0;
        float duration = 0.0F;
    };

    struct Result {
        std::vector<Clip> clips{};
        std::size_t vertices = 0;
        std::size_t bytes = 0;
    };

    [[nodiscard]] static Result bake(const Request& request);

  private:
    // Returns the path of the output in the content of the app, whose folders it makes.
    [[nodiscard]] static std::filesystem::path placeOutput(const Request& request);
};

} // namespace haylen::tools::model
