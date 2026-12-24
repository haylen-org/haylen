#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "haylen/3d/animation/Clip3D.hpp"
#include "haylen/3d/animation/Skin3D.hpp"
#include "haylen/3d/gltf/GltfAnimation3D.hpp"
#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/graphics/Copies3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/lighting/LightProbes3D.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics3d {

// The glTF document of an export of nodes with the work that it still waits for. The frame thread makes the objects of the document and lists here the data that fills them, which never changes, so a worker writes it into the buffer of the document.
struct ModelPlan3D {
    // The triangles of one level of detail of a mesh, which fill the mesh of the document at the same place in its list, with the material of the document of each slot of its submeshes.
    struct Mesh {
        std::shared_ptr<const Mesh3D::KeptData> kept;
        std::optional<Mesh3D::DrawRange> drawRange{};
        std::size_t level = 0;
        std::vector<std::size_t> materials{};
        bool skinned = false;
    };

    // The copies of the mesh of a node.
    struct Copies {
        std::size_t node = 0;
        Copies3D copies{};
    };

    // One property of the document that a track of a clip moves, with what multiplies the numbers of the track and how many numbers of each key the property takes, or all of them for 0.
    struct Channel {
        std::size_t track = 0;
        gltf::GltfAnimation3D::Channel target{};
        std::array<float, 4> scale{1.0F, 1.0F, 1.0F, 1.0F};
        std::size_t components = 0;
    };

    struct Clip {
        std::shared_ptr<const animation3d::Clip3D> clip;
        std::vector<Channel> channels{};
    };

    // One layer of a texture, which fills the image of the document at the same place in its list. The colors of a texture of linear light take the curve of sRGB, which the colors of glTF have. An image that keeps its values, such as a lightmap, never becomes a JPEG file, which changes them.
    struct Image {
        graphics::Texture texture{};
        int layer = 0;
        bool encodes = false;
        bool keepsValues = false;
    };

    // The baked light of the grid of light probes of a node, whose intensity scales it.
    struct LightProbes {
        std::size_t node = 0;
        lighting3d::LightProbes3D probes;
        float intensity = 1.0F;
    };

    // The faces of the cube that the reflection probes of nodes mirror, in the order of `gltf::GltfNode3D::ReflectionProbe`. Their images join the document once they are encoded.
    struct Reflections {
        std::vector<std::size_t> nodes{};
        std::array<graphics::Texture, 6> faces{};
    };

    gltf::GltfDocument3D document{};
    std::vector<Mesh> meshes{};

    // The skins fill the skins of the document at the same places.
    std::vector<std::shared_ptr<const animation3d::Skin3D>> skins{};
    std::vector<Copies> copies{};
    std::vector<Clip> clips{};
    std::vector<Image> images{};
    std::vector<LightProbes> lightProbes{};
    std::vector<Reflections> reflections{};

    // Sentences that tell what the file leaves out, each once.
    std::set<std::string> warnings{};
};

} // namespace haylen::graphics3d
