#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "3d/graphics/ModelAccessors3D.hpp"
#include "3d/graphics/ModelCopies3D.hpp"
#include "3d/graphics/ModelInstancer3D.hpp"
#include "3d/graphics/ModelPlan3D.hpp"
#include "3d/graphics/ModelVoices3D.hpp"
#include "haylen/3d/gltf/DracoEncoder3D.hpp"
#include "haylen/3d/graphics/ModelExport3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"

namespace haylen::graphics3d {

// Writes nodes of 3D into a GLB file. The frame that asks lists what the file holds, the frames after it read the images of the materials from the GPU one at a time, so an export never holds the pixels of more than one, besides the six faces of a reflection probe, whose light shares one scale, and the task pool encodes each image and writes the triangles, the keys and the file.
class ModelExporter3D final {
  public:
    // What an export reads of the graphics of 3D and of the engine, which live while it runs. The aspect is the width of the view over its height, which the cameras that keep their width take, and the encoder of Draco is null in an app without its plugin.
    struct Source {
        graphics::Device& device;
        core::JobSystem& jobs;
        ModelCopies3D& copies;
        const ModelVoices3D& voices;
        const ModelInstancer3D::Types& types;
        float aspect = 1.0F;
        const gltf::DracoEncoder3D* draco = nullptr;
    };

    ModelExporter3D() = delete;

    // Hands the file to the callback on the frame thread in a later frame, which a call whose owner ended never does. Throws as `Graphics3DPlugin::encodeModel` does.
    static void encode(const Source& source, std::span<const nodes3d::Node3D> nodes, const ModelExport3D& options, ModelExport3D::Callback done, core::Lifetime owner);

  private:
    // One export on its way, whose encoded images stand at the places of the images of its plan.
    struct Work;

    // The files of the six faces of a cube, whose light the scale multiplies.
    struct Faces {
        std::vector<std::vector<std::uint8_t>> files{};
        float scale = 1.0F;
    };

    // Tells on the frame thread what the file leaves out, each sentence once: what the nodes ask for before the images are read, and what the triangles hold once the file is written.
    static void logWarnings(ModelPlan3D& plan);
    static void readImage(const std::shared_ptr<Work>& work);
    static void encodeImage(const std::shared_ptr<Work>& work, graphics::Image image);
    static void keepImage(const std::shared_ptr<Work>& work, std::vector<std::uint8_t> file);

    // The faces of the reflection probes come after the images of the materials.
    static void readFace(const std::shared_ptr<Work>& work);
    static void encodeFaces(const std::shared_ptr<Work>& work);
    static void keepFaces(const std::shared_ptr<Work>& work, Faces faces);
    static void finish(const std::shared_ptr<Work>& work);

    // The parts that run on the task pool.
    [[nodiscard]] static std::vector<std::uint8_t> encodePixels(graphics::Image image, bool encodes, const ModelExport3D& options);
    [[nodiscard]] static std::vector<std::uint8_t> write(ModelPlan3D& plan, const std::vector<std::vector<std::uint8_t>>& images, const ModelExport3D& options, const gltf::DracoEncoder3D* draco);

    // Encodes the light of the faces of a cube, four floats for each pixel as `graphics::Device::readTextureLight` reads them, whose colors stand in the curve of sRGB where a face is encoded.
    [[nodiscard]] static Faces encodeLight(const std::vector<graphics::Device::TargetLight>& faces, const std::array<bool, 6>& encoded);
    static void writeSkin(ModelPlan3D& plan, std::size_t skin, ModelAccessors3D& accessors);
    static void writeCopies(ModelPlan3D& plan, const ModelPlan3D::Copies& copies, ModelAccessors3D& accessors);
    static void writeLightProbes(ModelPlan3D& plan, const ModelPlan3D::LightProbes& source, ModelAccessors3D& accessors);
};

} // namespace haylen::graphics3d
