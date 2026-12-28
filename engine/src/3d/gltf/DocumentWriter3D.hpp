#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "3d/gltf/BufferPacker3D.hpp"
#include "3d/gltf/ObjectWriter3D.hpp"
#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/core/Json.hpp"

namespace haylen::gltf {

// Turns a document into the JSON of a glTF file and the bytes of its binary chunk, the way back of the parser. The fields of the document win over the raw data of the extensions that they came from, whose keys that the document does not know stay as they are.
class DocumentWriter3D final {
  public:
    explicit DocumentWriter3D(const GltfDocument3D& source);

    [[nodiscard]] core::Json write();

    // The bytes of the binary chunk, which `write` completes.
    [[nodiscard]] std::span<const std::uint8_t> getBinary() const noexcept {
        return buffers.getBytes();
    }

  private:
    // The extensions whose data the document holds in its own fields, which the file lists only while an object carries them. An extension that carries no data on an object, such as the one of quantized meshes, stays listed as the document lists it.
    static constexpr std::array<std::string_view, 45> kHeldExtensions{
        "EXT_lights_ies", "EXT_lights_image_based", "EXT_mesh_gpu_instancing", "EXT_mesh_manifold", "EXT_meshopt_compression", "EXT_texture_webp", "HAYLEN_impostor", "HAYLEN_light_probes", "HAYLEN_lightmap", "HAYLEN_lod_errors", "HAYLEN_material_shader", "HAYLEN_reflection_probe", "HAYLEN_point_octree", "KHR_animation_pointer", "KHR_audio_emitter", "KHR_audio_graph", "KHR_draco_mesh_compression", "KHR_gaussian_splatting", "KHR_gaussian_splatting_compression_spz_2", "KHR_interactivity", "KHR_lights_punctual", "KHR_materials_anisotropy", "KHR_materials_clearcoat", "KHR_materials_diffuse_transmission", "KHR_materials_dispersion", "KHR_materials_emissive_strength", "KHR_materials_ior", "KHR_materials_iridescence", "KHR_materials_retroreflection", "KHR_materials_scatter", "KHR_materials_sheen", "KHR_materials_specular", "KHR_materials_transmission", "KHR_materials_unlit", "KHR_materials_variants", "KHR_materials_volume", "KHR_meshopt_compression", "KHR_node_hoverability", "KHR_node_selectability", "KHR_node_visibility", "KHR_texture_basisu", "KHR_texture_transform", "KHR_texture_video", "KHR_xmp_json_ld", "MSFT_lod",
    };

    [[nodiscard]] core::Json writeAsset();
    [[nodiscard]] core::Json writeImage(std::size_t index);
    [[nodiscard]] core::Json writeSampler(const GltfSampler3D& sampler);
    [[nodiscard]] core::Json writeTexture(const GltfTexture3D& texture);
    [[nodiscard]] core::Json writeAccessor(const GltfAccessor3D& accessor);
    [[nodiscard]] core::Json writeSparse(const GltfAccessor3D::Sparse& sparse);
    [[nodiscard]] core::Json writePrimitive(const GltfMesh3D::Primitive& primitive);
    void writeDraco(core::Json& extensions, const GltfMesh3D::Primitive& primitive) const;
    void writeSplats(core::Json& extensions, const GltfMesh3D::Primitive& primitive) const;
    void writePointOctree(core::Json& extensions, const GltfMesh3D::Primitive& primitive) const;
    [[nodiscard]] core::Json writeMesh(const GltfMesh3D& mesh);
    [[nodiscard]] core::Json writeNode(const GltfNode3D& node);
    void writeNodeExtensions(core::Json& extensions, const GltfNode3D& node) const;
    [[nodiscard]] core::Json writeSkin(const GltfSkin3D& skin);
    [[nodiscard]] core::Json writeCamera(const GltfCamera3D& camera);
    [[nodiscard]] core::Json writeAnimation(const GltfAnimation3D& animation);
    [[nodiscard]] core::Json writeChannel(const GltfAnimation3D::Channel& channel);
    [[nodiscard]] core::Json writeScene(const GltfScene3D& scene);
    [[nodiscard]] core::Json writeLight(const GltfLight3D& light);
    [[nodiscard]] core::Json writeImageLight(const GltfImageLight3D& light);
    [[nodiscard]] core::Json writeVideo(std::size_t index);
    [[nodiscard]] core::Json writeLightProfile(std::size_t index);

    [[nodiscard]] core::Json writeAudioClip(std::size_t index);
    [[nodiscard]] core::Json writeAudioSource(const GltfAudioSource3D& source);
    [[nodiscard]] core::Json writeAudioEmitter(const GltfAudioEmitter3D& emitter);
    void writeAudio(core::Json& extensions);

    // The extensions of the document itself, whose lists of lights, videos, sounds, variants, behavior graphs and packets the document holds in its own.
    [[nodiscard]] core::Json writeDocumentExtensions();
    void writeExtensionLists(core::Json& root) const;

    [[nodiscard]] static core::Json writeAttributes(const std::vector<GltfMesh3D::Attribute>& attributes);

    // Writes the flag of a node that an extension gives, which a node without the extension holds as true.
    static void setFlag(core::Json& extensions, std::string_view extension, std::string_view key, bool value);

    // The place of a buffer view that the file always holds, such as the one of an image.
    [[nodiscard]] std::size_t getView(std::size_t view) const;

    // Writes every item of a list of the document in its place, and leaves an empty list out, which the format does not take.
    template <typename Item, typename Write> static void setList(core::Json& object, std::string_view key, const std::vector<Item>& items, Write&& write) {
        core::Json list = core::Json::array();
        for (const Item& item : items) {
            list.push_back(write(item));
        }

        ObjectWriter3D::set(object, key, std::move(list), core::Json::array());
    }

    const GltfDocument3D& document;
    ObjectWriter3D objects;
    BufferPacker3D buffers;
    std::set<std::string> required;
};

} // namespace haylen::gltf
