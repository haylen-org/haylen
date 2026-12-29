#include "3d/graphics/ImpostorCaptures3D.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "3d/graphics/DrawItem3D.hpp"
#include "3d/graphics/SurfaceBits3D.hpp"
#include "3d/graphics/ViewPreparations3D.hpp"
#include "3d/graphics/ViewSight3D.hpp"
#include "haylen/3d/graphics/Features3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/Wind3D.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::graphics3d {

void ImpostorCaptures3D::checkImpostor(const Mesh3D& mesh, const std::vector<Material3D>& materials) const {
    if (!mesh.isValid() || materials.empty() || !std::ranges::all_of(materials, &Material3D::isValid)) {
        throw std::invalid_argument("An impostor needs the mesh of a model and its materials.");
    }

    constexpr std::array<std::string_view, 1> kMask{"mask"};
    const Features3D& features = shared.shaders.getFeatures();
    std::optional<std::string_view> missing = features.findMissingPackage("impostorbake3d");
    if (!missing) {
        missing = features.findMissing(kMask);
    }

    if (missing) {
        throw std::invalid_argument(features.describeMissing(*missing));
    }

    if (!shared.deviceSupport.samplesDepth() || !shared.device.getGpu().getCapabilities().getFormat(gpu::Device::PixelFormat::Rgba16Float).render) {
        throw std::invalid_argument("This device samples no depth image of 3D views or draws into no images of half floats, which the bake of an impostor needs. Bake the impostor with \"haylen app bake impostors\" instead.");
    }

    for (const MeshData3D::Submesh& submesh : mesh.getSubmeshes(0)) {
        const Material3D& material = DrawItem3D::getMaterial(materials, submesh.material);
        if (DrawItem3D::getQueue(material) > DrawItem3D::Queue::Mask) {
            throw std::invalid_argument("An impostor holds one surface at each of its points, so it takes no material that shows what lies behind it. Give the material the alpha mode \"mask\" or \"opaque\".");
        }

        if (!material.hasShader()) {
            continue;
        }

        Material3D::Options look = material.getOptions();
        const std::uint64_t surface = SurfaceVariants3D::getSurfaceBits(mesh, material, SurfaceVariants3D::getPipelineBits(mesh, material, false, false));
        static_cast<void>(variants.getVariant(look.shader, surface & ~(SurfaceBits3D::kLayoutBits | SurfaceBits3D::kContourNormalsBit), SurfaceVariants3D::Pass::Surfaces));
        look.model = Material3D::Model::Unlit;
        static_cast<void>(variants.getVariant(look.shader, SurfaceVariants3D::getPipelineBits(mesh, Material3D::create(look), false, false) & SurfaceBits3D::kMeshVariantBits, SurfaceVariants3D::Pass::View));
    }
}

// The views of impostors land in no image of the app, so the entries of all of them go into one small target that nobody reads.
void ImpostorCaptures3D::drawImpostors(graphics::FrameSource& source) {
    impostors.deliver();
    try {
        const std::vector<ImpostorBakes3D::Cell> cells = impostors.takeCells();
        if (cells.empty()) {
            return;
        }

        if (!impostorTarget.isValid()) {
            impostorTarget = shared.device.createRenderTarget(ViewPreparations3D::kPreparedSide, ViewPreparations3D::kPreparedSide, {.filter = graphics::Texture::Filter::Nearest}, {.announcesLoss = false});
        }

        shared.stillParameters = shared.parameters;
        shared.stillParameters.remove(Wind3D::kCollection);
        const auto [format, samples] = cameraChecks.checkCamera(cells.front().camera);
        // clang-format off
        shared.captureInto(impostorTarget, math::Color::transparent(), [&] {
            for (const ImpostorBakes3D::Cell& cell : cells) {
                const auto side = static_cast<float>(cell.side);
                const ViewSight3D sight{.camera = &cell.camera, .position = cell.camera.position, .width = cell.side, .height = cell.side, .viewMatrix = cell.camera.getViewMatrix(), .projection = cell.camera.getProjectionMatrix({side, side}, shared.depth.depthRange, shared.depth.reversedDepth), .area = {0.0F, 0.0F, side, side}, .feedsWorld = true, .impostor = cell.slot};
                shared.composer.addEntry(source, viewPlanner.addView(cell.world, sight, sight.area, samples, format), 0);
            }
        });
        // clang-format on
    } catch (const std::invalid_argument& error) {
        impostors.fail(core::Failure::from(error));
    }
}

void ImpostorCaptures3D::bakeImpostor(const Mesh3D& mesh, std::vector<Material3D> materials, const Impostor3D::Options& options, Renderer3D::ImpostorCallback done, core::Lifetime owner) {
    checkImpostor(mesh, materials);
    bool streams = mesh.isStreamed();
    std::uint64_t digest = 0;
    for (const Material3D& material : materials) {
        streams = stillness.foldSurface(digest, mesh, material) || streams;
    }

    impostors.add({.mesh = mesh, .materials = std::move(materials), .options = options, .streams = streams}, std::move(done), std::move(owner));
    shared.shaders.preload();
}

} // namespace haylen::graphics3d
