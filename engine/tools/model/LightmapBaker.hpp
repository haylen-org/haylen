#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "haylen/3d/gltf/Document.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/math/Color.hpp"
#include "model/BakeScene.hpp"
#include "model/BakedSky.hpp"
#include "model/LightTracer.hpp"
#include "model/LightmapCopies.hpp"
#include "model/LightmapFile.hpp"
#include "model/LightmapPages.hpp"
#include "model/LightmapRegion.hpp"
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

        // The threads that the bake runs on, every processor of the machine with 0. The light is the same for any count.
        std::uint32_t threads = 0;

        static void describe(core::TypeBuilder<Options>& type);
    };

    // What to bake: the app folder, the model and the output in its content, the panorama of the content or the color that lights the scene from around it, in place of the image-based light of the file, the nodes that the app moves and the nodes whose lights stay out of the lightmaps.
    struct Request {
        std::filesystem::path app{};
        std::string model{};
        std::string output{};
        std::string sky{};
        std::optional<math::Color> skyColor{};
        std::vector<std::string> moving{};
        std::vector<std::string> realTime{};
        Options options{};

        // Hears the share of the texels that are done, in percent, as it grows.
        std::function<void(int percent)> progress{};
    };

    struct Result {
        std::size_t copies = 0;
        std::size_t lights = 0;
        std::size_t texels = 0;
        std::vector<LightmapPages::Size> pages{};
        std::vector<LightmapCopies::Skipped> skipped{};
        std::size_t bytes = 0;
    };

    // Throws `std::invalid_argument` with a sentence that names the file for an output that is no glTF file beside the model, for a model that holds lightmaps already or shows no mesh that takes one, and for a mesh that does not fit a page.
    [[nodiscard]] static Result bake(const Request& request);

  private:
    // The share of the rays of a texel that meet the back of a wall from which on the texel lies inside it.
    static constexpr float kInside = 0.5F;

    // The nodes whose lights bake, and those lights in the scene.
    struct Lights {
        std::vector<std::size_t> nodes{};
        std::vector<BakeScene::Light> lights{};
    };

    LightmapBaker(const Request& bakeRequest, const LightmapCopies& bakeCopies, const BakeScene& scene);

    static void checkRequest(const Request& request);
    static void checkSource(const gltf::Document& document);
    [[nodiscard]] static Lights collectLights(const gltf::Document& document, const graphics3d::ModelData3D& model, const StillNodes& still, const Request& request);
    [[nodiscard]] static BakedSky readSky(const io::Package& package, const gltf::Document& document, const Request& request);
    [[nodiscard]] static BakedSky::Image readPanorama(const io::Package& package, const std::string& path);
    [[nodiscard]] static BakedSky::Image makeImage(int width, int height, const std::vector<float>& light);

    [[nodiscard]] LightmapPages::Layout pack() const;

    // Bakes the regions of the nodes on a page and returns the page.
    [[nodiscard]] LightmapFile::Page bakePage(const LightmapPages::Layout& layout, std::size_t page);
    [[nodiscard]] LightmapRegion bakeRegion(const LightmapCopies::Mesh& mesh, const LightmapCopies::Copy& copy, std::uint32_t seed) const;
    void report(std::size_t texels);

    // Writes a finished region into a page of four floats for each texel, with the border around it.
    static void place(const LightmapRegion& region, LightmapPages::Place place, LightmapPages::Size size, std::vector<float>& page);

    const Request& request;
    const LightmapCopies& copies;
    std::vector<LightTracer> tracers;
    std::size_t texels = 0;
    std::size_t done = 0;
    int percent = 0;
};

} // namespace haylen::tools::model
