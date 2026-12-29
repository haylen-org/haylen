#pragma once

#include <array>
#include <cstddef>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/animation/Clip3D.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/3d/animation/Skin3D.hpp"
#include "haylen/3d/graphics/MapTexture3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/3d/graphics/Splats3D.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::core {
template <typename T> class TypeBuilder;
}

namespace haylen::gltf {
struct GltfDocument3D;
}

namespace haylen::graphics {
class Device;
}

namespace haylen::graphics3d {

class Shaders3D;

// Shared handle to a model, the asset `model3d` of a glTF file: its meshes, materials and textures on the GPU, which every instance of the model shares, the nodes and scenes of the file, and the skeleton, skins and clips that move them. A model changes only when hot reload reads its file again, which every handle of it then shows, and `Graphics3DPlugin::instantiate` places it in a tree of 3D nodes as often as the app asks.
class Model3D final {
    struct State;

  public:
    // Makes a model on the frame thread in steps, one texture, material, mesh or image of a cloud at a time, so the asset type `model3d` spreads the uploads of a large model over the frames that follow within the upload budget of the asset manager. It owns the data and lets go of the pixels of each texture and the vertices of each mesh once their step ran, so a large model never lies whole in the memory of the processor and of the GPU at once.
    class Upload final {
      public:
        // Packs the clouds of gaussian splats of the model, on any thread. The textures and the meshes keep a copy of their content for a GPU device that replaces a lost one unless `keepContent` is `false`, for a model that `restore` brings back from its file. Throws as `Splats3D::Upload` does.
        Upload(ModelData3D source, const gpu::Device::Capabilities& capabilities, bool keepContent = true);

        // Makes the next texture, material or mesh, and returns true once nothing is left, and true again for every later call. Throws as `create` does.
        bool step(graphics::Device& device, const Shaders3D& shaders);

        // The model, once every step ran. Throws `std::logic_error` while steps are left.
        [[nodiscard]] Model3D finish();

        // The data without what the steps that ran let go of, until `finish` takes the rest.
        [[nodiscard]] const ModelData3D& getData() const noexcept {
            return data;
        }

      private:
        [[nodiscard]] Material3D makeMaterial(graphics::Device& device, const Shaders3D& shaders, const ModelData3D::Material& material);

        // The material that draws the surface shader of a material of the file, with the textures that it reads.
        [[nodiscard]] Material3D makeSurface(graphics::Device& device, const Material3D::Options& look, const ModelData3D::Surface& surface) const;

        void addTexture(graphics::Device& device, ModelData3D::Texture texture);
        void addMesh(graphics::Device& device, ModelData3D::Mesh mesh);
        [[nodiscard]] std::vector<Material3D> getSlots(std::span<const std::optional<std::size_t>> slotMaterials);
        [[nodiscard]] lighting3d::Environment3D makeEnvironment(const ModelData3D::Environment& environment) const;
        [[nodiscard]] lighting3d::Environment3D makeReflections(const ModelData3D::Reflections& reflections) const;
        void setFaces(lighting3d::Environment3D::Options& options, const std::array<std::size_t, 6>& faces) const;

        ModelData3D data;
        bool keepContent = true;
        std::shared_ptr<State> made;
        std::vector<std::optional<Splats3D::Upload>> clouds;
        std::map<const MapTexture3D::Layers*, graphics::Texture> mapTextures;
        std::optional<Material3D> fallback;
        std::size_t textures = 0;
        std::size_t materials = 0;
        std::size_t meshes = 0;
    };

    // Makes the model of the data that `ModelData3D::fromGltf` read, on the frame thread, in one go: a texture for each texture of the data, a material for each material, with the default material of glTF for the primitives without one, a mesh for each mesh with triangles and a cloud for each mesh with gaussian splats. Throws as `graphics::Device::createTexture`, `MapTexture3D::create`, `Mesh3D::create`, `Material3D::create` and `Splats3D::create` do.
    [[nodiscard]] static Model3D create(graphics::Device& device, const Shaders3D& shaders, ModelData3D data);

    // A node of a model that code makes instead of a file: its name, its parent by its place among the nodes, which stands before it, or none for a node at the root, its place in its parent, and the mesh that it draws with the material of each slot, the last material for the slots past the list, or no mesh for a node that only holds others.
    struct Part {
        std::string name{};
        std::optional<std::size_t> parent{};
        math::Transform3D transform{};
        Mesh3D mesh{};
        std::vector<Material3D> materials{};
    };

    // Makes a model of the meshes and materials that the app made, such as those that it read from a file of a format of its own, with one scene of the nodes. The model takes the name as its file, and a node without a name of its own takes the name `/nodes/` with its place, such as `/nodes/2`, as a node of a file does. Throws `std::invalid_argument` for a parent that does not stand before its node, a transform whose numbers are not finite, a mesh without a material and materials without a mesh.
    [[nodiscard]] static Model3D fromParts(std::string name, std::vector<Part> parts);

    // Returns a model that shares the state of the model that `owner` holds and keeps `owner` alive for as long as it lives, such as the asset of a file, which the cache of assets keeps while a model of it lives.
    [[nodiscard]] static Model3D share(std::shared_ptr<const Model3D> owner) noexcept;

    // A texture of the model that plays a video of its file, a dynamic one that holds its poster until the plugin of the graphics of 3D plays the video in it.
    struct Video {
        graphics::Texture texture;
        ModelData3D::Video source;
    };

    Model3D() = default;

    static void describe(core::TypeBuilder<Model3D>& type);

    [[nodiscard]] bool isValid() const noexcept {
        return state != nullptr;
    }

    // The file that the model came from, and the packet of metadata of `KHR_xmp_json_ld` that its asset names, such as its title, author and license, or null for a file without one.
    [[nodiscard]] const std::string& getFile() const;
    [[nodiscard]] const core::Json& getMetadata() const;

    [[nodiscard]] std::span<const graphics::Texture> getTextures() const;
    // The textures of the model that play a video, which play while a copy of the model that `Graphics3DPlugin::instantiate` placed lives.
    [[nodiscard]] std::span<const Video> getVideos() const;
    // The sounds of the file, which each copy of the model that `Graphics3DPlugin::instantiate` placed plays on its own, or null for a file without them.
    [[nodiscard]] const std::shared_ptr<const ModelData3D::Sounds>& getSounds() const;

    // The materials of the file and their names, in its order, which `ModelData3D::Material` describes. Two materials may share one name, as glTF allows, and `findMaterial` returns the place of the first one of a name, or nothing when the file lacks it.
    [[nodiscard]] std::span<const Material3D> getMaterials() const;
    [[nodiscard]] std::span<const std::string> getMaterialNames() const;
    [[nodiscard]] std::optional<std::size_t> findMaterial(std::string_view name) const;

    // The meshes of the file, a mesh without triangles an invalid handle, such as a mesh of splats alone, and the cloud of gaussian splats, the lines, the points and the large cloud of points of each mesh, if it holds them.
    [[nodiscard]] std::span<const Mesh3D> getMeshes() const;
    [[nodiscard]] const std::optional<Splats3D>& getSplats(std::size_t mesh) const;
    [[nodiscard]] const std::shared_ptr<const LineData3D>& getLines(std::size_t mesh) const;
    [[nodiscard]] const std::shared_ptr<const PointData3D>& getPoints(std::size_t mesh) const;
    [[nodiscard]] const std::shared_ptr<const PointCloudData3D>& getPointCloud(std::size_t mesh) const;

    // The material of each submesh of a mesh, which is the default material of glTF for a primitive without one, as the file gives it or in a variant of its materials by its place among `getMaterialVariants`.
    [[nodiscard]] std::span<const Material3D> getMeshMaterials(std::size_t mesh) const;
    [[nodiscard]] std::span<const Material3D> getMeshMaterials(std::size_t mesh, std::size_t variant) const;

    // The first slot of a mesh whose material in the file has the name, a place in the list of `getMeshMaterials`, such as to give the doors of a copy a paint of their own, or nothing when no slot has it.
    [[nodiscard]] std::optional<std::size_t> findMaterialSlot(std::size_t mesh, std::string_view name) const;

    // The names of the variants of the materials of the file, which the extension `KHR_materials_variants` gives, such as the colors that a product comes in.
    [[nodiscard]] std::span<const std::string> getMaterialVariants() const;

    // The place of a variant of the materials among `getMaterialVariants`, or nothing when the file lacks it.
    [[nodiscard]] std::optional<std::size_t> findMaterialVariant(std::string_view name) const;

    // The weights of the morph targets of a mesh that its nodes start from, unless a node gives its own.
    [[nodiscard]] std::span<const float> getMeshWeights(std::size_t mesh) const;

    // The nodes of the file, each with its name, its place in the hierarchy, its transform and its mesh, and the nodes at the root of the scene that the file shows.
    [[nodiscard]] std::span<const ModelData3D::Node> getNodes() const;
    [[nodiscard]] std::span<const std::size_t> getRoots() const;

    // The scenes of the file with the names that `ModelData3D::scenes` describes, the place among them of the one that the file shows, and the place of the scene of a name, or nothing when the file lacks it.
    [[nodiscard]] std::span<const ModelData3D::Scene> getScenes() const;
    [[nodiscard]] std::size_t getScene() const;
    [[nodiscard]] std::optional<std::size_t> findScene(std::string_view name) const;

    // The skeleton of every skin of the file, null for a file without skins, the skins over it, and the clips of the animations of the file.
    [[nodiscard]] const std::shared_ptr<const animation3d::Skeleton3D>& getSkeleton() const;
    [[nodiscard]] std::span<const std::shared_ptr<const animation3d::Skin3D>> getSkins() const;
    [[nodiscard]] std::span<const std::shared_ptr<const animation3d::Clip3D>> getClips() const;

    // The primitives of points and lines of the file that the model does not draw, as `ModelData3D::skippedPrimitives` tells.
    [[nodiscard]] std::size_t getSkippedPrimitives() const;

    // The channels of the animations of the file that the clips of the model do not key, such as a pointer of `KHR_animation_pointer` to the aspect ratio of a camera or to a property of an extension that Haylen does not read.
    [[nodiscard]] std::size_t getSkippedChannels() const;

    // The environment of the image-based light of `EXT_lights_image_based` that the scene of the file shows, with a sky of the faces of its reflection and ambient harmonics, which a world or a camera takes to light the model as its file intends, or none for a file without one.
    [[nodiscard]] const std::optional<lighting3d::Environment3D>& getEnvironment() const;

    // The names of the behavior graphs of `KHR_interactivity` of the file by the rule of `ModelData3D::behaviors`, which run in each copy of the model that `Graphics3DPlugin::instantiate` places, the place among them of the one that runs unless the app picks another, and the objects that their pointers name, or null for a file without graphs.
    [[nodiscard]] std::span<const std::string> getBehaviors() const;
    [[nodiscard]] std::size_t getBehavior() const;
    [[nodiscard]] const std::shared_ptr<const gltf::GltfDocument3D>& getObjects() const;

    // Gives the textures and the meshes of the model the content of one that was made again from the same file, once another GPU device replaced a lost one. Throws `std::runtime_error` when the file holds other textures or meshes since.
    void restore(graphics::Device& device, const Model3D& made) const;

    [[nodiscard]] bool operator==(const Model3D& other) const noexcept {
        return state == other.state;
    }

  private:
    friend class ModelCopies3D;

    explicit Model3D(std::shared_ptr<State> value) noexcept : state(std::move(value)) {}

    [[nodiscard]] const State& getState() const;

    // Adds the mesh of a node with its materials to the model that `fromParts` makes, and returns its place among the meshes.
    [[nodiscard]] static std::size_t addPart(State& made, const Part& part);

    // Puts the content of `fresh`, which keeps it, into the state that every handle of the model shares, and returns a model of the content it had.
    [[nodiscard]] Model3D take(const Model3D& fresh);

    std::shared_ptr<State> state;
};

} // namespace haylen::graphics3d
