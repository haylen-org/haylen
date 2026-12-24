#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "3d/graphics/LightmapRegion3D.hpp"
#include "3d/graphics/LightmapTexels3D.hpp"
#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec4.hpp"
#include "model/BakeScene.hpp"
#include "model/BakedSky.hpp"
#include "model/LightTracer.hpp"
#include "model/LightmapCopies.hpp"
#include "model/LightmapFile.hpp"
#include "model/LightmapPages.hpp"
#include "model/ProbeBaker.hpp"
#include "model/ShadowChannels.hpp"
#include "model/StillNodes.hpp"

namespace haylen::tools::model {

// Bakes the light of the scene that a glTF file shows into lightmaps: the direct light of its lights, its glowing surfaces and its sky and the light that bounces between its surfaces, for every mesh that stands still. It writes the scene with its lightmaps into another file, and the same file bakes into the same bytes on every machine.
class LightmapBaker final {
  public:
    // How a bake samples the light. The type `LightmapBake` of the type registry describes them with their ranges, which `haylen app bake lightmaps` checks.
    struct Options {
        float density = 16.0F;
        std::uint32_t size = 2048;
        std::uint32_t samples = 256;
        std::uint32_t bounces = 8;
        float lightRadius = 0.05F;
        float skyIntensity = 1.0F;

        // Whether the bake also keeps where the light of each texel comes from, by which the normal maps of the materials shade it, and whether the materials read the lightmaps through a cubic filter.
        bool directional = false;
        bool bicubic = false;

        // Whether the bake also makes the light for what moves, a grid of light probes with a probe at least every so many meters, and what the rooms look like for what mirrors them, a cube with so many pixels along each side of a face.
        bool lightProbes = false;
        float probeSpacing = 1.5F;
        bool reflectionProbes = false;
        std::uint32_t probeResolution = 128;

        // The threads that the bake runs on, every processor of the machine with 0. The light is the same for any count.
        std::uint32_t threads = 0;

        static void describe(core::TypeBuilder<Options>& type);
    };

    // What to bake: the app folder, the model and the output in its content, the panorama of the content or the color that lights the scene from around it, in place of the image-based light of the file, the nodes that the app moves, the nodes of the rooms that take probes of their own in place of one box around the whole scene, the nodes whose lights stay out of the lightmaps and the nodes of the mixed lights, whose bounced light and shadows bake while the app draws their direct light.
    struct Request {
        std::filesystem::path app{};
        std::string model{};
        std::string output{};
        std::string sky{};
        std::optional<math::Color> skyColor{};
        std::vector<std::string> moving{};
        std::vector<std::string> rooms{};
        std::vector<std::string> realTime{};
        std::vector<std::string> mixed{};
        Options options{};

        // Hears the share of the bake that is done, in percent, as it grows.
        std::function<void(int percent)> progress{};
    };

    struct Result {
        std::size_t copies = 0;
        std::size_t lights = 0;
        std::size_t mixed = 0;
        std::size_t texels = 0;
        std::vector<LightmapPages::Size> pages{};

        // The probes that the bake made, by the names of their rooms, whose light is in the file.
        std::vector<ProbeBaker::Grid> grids{};
        std::vector<ProbeBaker::Reflection> reflections{};
        std::vector<LightmapCopies::Skipped> skipped{};

        // The nodes whose light may run from one part of the mesh into another.
        std::vector<std::string> crowded{};

        // The extensions that the file no longer holds, since the bake could not follow what they name.
        std::vector<std::string> droppedExtensions{};
        std::size_t bytes = 0;
    };

    // Throws `std::invalid_argument` with a sentence that names the file for an output that is no glTF file beside the model, for a model that holds lightmaps already or shows no mesh that takes one, and for a mesh that does not fit a page or a room that does not fit a grid of probes.
    [[nodiscard]] static Result bake(const Request& request);

  private:
    // The nodes whose lights bake whole, the mixed lights by their nodes, and all of them in the scene.
    struct Lights {
        std::vector<std::size_t> nodes{};
        std::vector<ShadowChannels::Light> mixed{};
        std::vector<BakeScene::Light> lights{};
    };

    // The texels of a page, the light as four floats for each one, and the directions and the shadow masks as four bytes for each, empty for a bake without them.
    struct PageTexels {
        std::vector<float> light{};
        std::vector<std::uint8_t> directions{};
        std::vector<std::uint8_t> masks{};
    };

    LightmapBaker(const Request& bakeRequest, const LightmapCopies& bakeCopies, const BakeScene& scene, std::span<const ShadowChannels::Light> mixedLights);

    static void checkRequest(const Request& request);
    static void checkSource(const gltf::GltfDocument3D& document);
    [[nodiscard]] static ProbeBaker::Options getProbeOptions(const Options& options) noexcept;
    [[nodiscard]] static unsigned getThreads(const Options& options) noexcept;

    // Marks the nodes of the names in a list of every node of the file.
    [[nodiscard]] static std::vector<bool> findLights(const gltf::GltfDocument3D& document, const std::vector<std::string>& names);
    [[nodiscard]] static Lights collectLights(const gltf::GltfDocument3D& document, const graphics3d::ModelData3D& model, const StillNodes& still, const Request& request);
    [[nodiscard]] static BakedSky readSky(const io::Package& package, const gltf::GltfDocument3D& document, const Request& request);
    [[nodiscard]] static BakedSky::Image readPanorama(const io::Package& package, const std::string& path);
    [[nodiscard]] static BakedSky::Image makeImage(int width, int height, const std::vector<float>& light);

    [[nodiscard]] LightmapPages::Layout pack() const;

    // Bakes the regions of the nodes on a page and returns the page.
    [[nodiscard]] LightmapFile::Page bakePage(const LightmapPages::Layout& layout, std::size_t page);
    [[nodiscard]] graphics3d::LightmapRegion3D bakeRegion(const LightmapCopies::Mesh& mesh, const LightmapCopies::Copy& copy, std::uint32_t seed) const;

    // The share of the direct light of the mixed lights of each channel that reaches the points of a texel, 0 where none of them shines.
    [[nodiscard]] math::Vec4 getMask(std::span<const graphics3d::LightmapTexels3D::Surface> points, std::uint32_t seed) const;
    void report(std::size_t finished);

    // Writes a finished region into a page, with the border around it.
    static void place(const graphics3d::LightmapRegion3D& region, LightmapPages::Place place, LightmapPages::Size size, PageTexels& page);

    // The mean of the directions of a texel in the frame of its lightmap, from -1 to 1 along each axis, as the colors of an image, whose length tells how much of the light agrees on it.
    [[nodiscard]] static std::array<std::uint8_t, 4> encodeDirection(math::Vec4 directions) noexcept;
    [[nodiscard]] static std::uint8_t toByte(float share) noexcept;

    const Request& request;
    const LightmapCopies& copies;
    std::span<const ShadowChannels::Light> mixed;
    std::vector<LightTracer> tracers;
    std::size_t texels = 0;

    // The texels of the bake with what the probes take, and those that are done.
    std::size_t work = 0;
    std::size_t done = 0;
    int percent = 0;
};

} // namespace haylen::tools::model
