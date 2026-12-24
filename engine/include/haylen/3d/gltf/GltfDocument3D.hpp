#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/gltf/GltfAccessor3D.hpp"
#include "haylen/3d/gltf/GltfAnimation3D.hpp"
#include "haylen/3d/gltf/GltfAsset3D.hpp"
#include "haylen/3d/gltf/GltfAudioClip3D.hpp"
#include "haylen/3d/gltf/GltfAudioEmitter3D.hpp"
#include "haylen/3d/gltf/GltfAudioGraph3D.hpp"
#include "haylen/3d/gltf/GltfAudioSource3D.hpp"
#include "haylen/3d/gltf/GltfBuffer3D.hpp"
#include "haylen/3d/gltf/GltfBufferView3D.hpp"
#include "haylen/3d/gltf/GltfCamera3D.hpp"
#include "haylen/3d/gltf/GltfImage3D.hpp"
#include "haylen/3d/gltf/GltfImageLight3D.hpp"
#include "haylen/3d/gltf/GltfLight3D.hpp"
#include "haylen/3d/gltf/GltfLightProfile3D.hpp"
#include "haylen/3d/gltf/GltfMaterial3D.hpp"
#include "haylen/3d/gltf/GltfMesh3D.hpp"
#include "haylen/3d/gltf/GltfNode3D.hpp"
#include "haylen/3d/gltf/GltfSampler3D.hpp"
#include "haylen/3d/gltf/GltfScene3D.hpp"
#include "haylen/3d/gltf/GltfSkin3D.hpp"
#include "haylen/3d/gltf/GltfTexture3D.hpp"
#include "haylen/3d/gltf/GltfVideo3D.hpp"
#include "haylen/3d/nodes/BehaviorGraphData3D.hpp"
#include "haylen/core/Json.hpp"

namespace haylen::graphics {
class Image;
class ImageDecoders;
} // namespace haylen::graphics

namespace haylen::gltf {

// A glTF 2.0 file as CPU-side data that a renderer, physics or a tool reads: every object of the file by its index in the file, with the bytes of its buffers loaded and its images still encoded. The reader checks every rule of the specification before it hands a document out, so every index points at an object, every accessor fits its buffer view and the data obeys the rules of its use.
struct GltfDocument3D {
    // The file as the reader named it, such as `models/ship.glb`, which messages name.
    std::string file;
    GltfAsset3D asset;

    // The scene to show when the app names none.
    std::optional<std::size_t> scene;
    std::vector<GltfScene3D> scenes;
    std::vector<GltfNode3D> nodes;
    std::vector<GltfMesh3D> meshes;
    std::vector<GltfMaterial3D> materials;
    std::vector<GltfTexture3D> textures;
    std::vector<GltfSampler3D> samplers;
    std::vector<GltfImage3D> images;
    std::vector<GltfVideo3D> videos;
    std::vector<GltfCamera3D> cameras;
    std::vector<GltfLight3D> lights;
    std::vector<GltfImageLight3D> imageLights;
    std::vector<GltfLightProfile3D> lightProfiles;

    // The sounds, the sources and the emitters of `KHR_audio_emitter` and the graphs of `KHR_audio_graph` between them.
    std::vector<GltfAudioClip3D> audioClips;
    std::vector<GltfAudioSource3D> audioSources;
    std::vector<GltfAudioEmitter3D> audioEmitters;
    std::vector<GltfAudioGraph3D> audioGraphs;

    // The names of the variants of the materials of the document, which the extension `KHR_materials_variants` gives and the primitives map to their materials.
    std::vector<std::string> variants;
    std::vector<GltfSkin3D> skins;
    std::vector<GltfAnimation3D> animations;
    std::vector<GltfAccessor3D> accessors;
    std::vector<GltfBufferView3D> bufferViews;
    std::vector<GltfBuffer3D> buffers;
    // The behavior graphs of `KHR_interactivity`, which `nodes3d::BehaviorGraph3D` compiles, and the one that runs unless the app picks another. A graph that breaks a rule of the extension holds only its name and the sentence that says which one.
    std::vector<nodes3d::BehaviorGraphData3D> behaviors;
    std::size_t behavior = 0;

    // The packets of metadata of `KHR_xmp_json_ld`, each an object of JSON-LD, such as the title, the author and the license of the file, which the asset, the scenes, the nodes, the meshes, the materials, the images and the animations name by their places.
    std::vector<core::Json> xmpPackets;
    std::vector<std::string> extensionsUsed;
    std::vector<std::string> extensionsRequired;
    core::Json extras;
    core::Json extensions;

    // The encoded bytes of an image, from its buffer view or from what the reader loaded, and none for an image that the reader left in its file. Throws `std::out_of_range` for an image the document lacks.
    [[nodiscard]] std::span<const std::uint8_t> getImageBytes(std::size_t image) const;

    // The text of a light profile of `EXT_lights_ies`, from its buffer view or from what the reader loaded. Throws `std::out_of_range` for a profile the document lacks.
    [[nodiscard]] std::span<const std::uint8_t> getLightProfileBytes(std::size_t profile) const;

    // The encoded bytes of a video of `KHR_texture_video`, from its buffer view or its `data:` URI, or nothing for a video in a file beside the document, which `GltfVideo3D::path` names. Throws `std::out_of_range` for a video the document lacks.
    [[nodiscard]] std::span<const std::uint8_t> getVideoBytes(std::size_t video) const;

    // The encoded bytes of a sound of `KHR_audio_emitter`, from its buffer view or from what the reader loaded. Throws `std::out_of_range` for a sound the document lacks.
    [[nodiscard]] std::span<const std::uint8_t> getAudioBytes(std::size_t clip) const;

    // The bytes of a buffer view that one resource takes whole, such as the compressed splats or the octree of the points of a primitive. Throws `std::out_of_range` for a buffer view the document lacks.
    [[nodiscard]] std::span<const std::uint8_t> getViewBytes(std::size_t bufferView) const;

    // Decodes an image through the decoders of images, which refuse an image longer than `maxSide` on a side before they decode a pixel. Throws `std::out_of_range` for an image the document lacks and `std::runtime_error` for bytes that do not decode.
    [[nodiscard]] graphics::Image decodeImage(std::size_t image, int maxSide, const graphics::ImageDecoders& decoders) const;

    // The packet of metadata that an object names in its `extensions`, such as those of the asset for the license of the file, or null for an object that names none.
    [[nodiscard]] const core::Json* findXmpPacket(const core::Json& objectExtensions) const;

    // The length of an animation in seconds, the latest time of the inputs of its samplers. Throws `std::out_of_range` for an animation the document lacks.
    [[nodiscard]] float getDuration(std::size_t animation) const;

  private:
    // The bytes of a resource of the document, an image, a video, a sound, a light profile, compressed splats or an octree of points, from its buffer view, or the bytes that the reader loaded for it.
    [[nodiscard]] std::span<const std::uint8_t> getResourceBytes(const std::optional<std::size_t>& bufferView, std::span<const std::uint8_t> data, std::string_view what) const;
};

} // namespace haylen::gltf
