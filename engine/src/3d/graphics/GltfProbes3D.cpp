#include "3d/graphics/GltfProbes3D.hpp"

#include <format>
#include <optional>
#include <stdexcept>
#include <utility>

#include "3d/graphics/GltfEnvironment3D.hpp"
#include "haylen/3d/gltf/AccessorReader3D.hpp"
#include "haylen/3d/gltf/GltfReadError3D.hpp"
#include "haylen/3d/lighting/LightHarmonics3D.hpp"
#include "haylen/3d/lighting/LightProbes3D.hpp"
#include "haylen/3d/lighting/ReflectionProbe3D.hpp"

namespace haylen::graphics3d {

lighting3d::LightProbeGrid3D GltfProbes3D::readGrid(const gltf::GltfDocument3D& document, std::size_t node) {
    const gltf::GltfNode3D::LightProbes& source = *document.nodes[node].lightProbes;
    const std::vector<float> values = gltf::AccessorReader3D::readFloats(document, source.harmonics);
    constexpr std::size_t kFloats = lighting3d::LightHarmonics3D::kCount * 3;
    lighting3d::LightProbes3D::Options options{.counts = {static_cast<int>(source.counts[0]), static_cast<int>(source.counts[1]), static_cast<int>(source.counts[2])}, .harmonics = std::vector<lighting3d::LightHarmonics3D>(values.size() / kFloats)};
    for (std::size_t value = 0; value < values.size(); value += 3) {
        options.harmonics[value / kFloats].colors[value % kFloats / 3] = {values[value], values[value + 1], values[value + 2]};
    }

    if (source.weights) {
        options.weights = gltf::AccessorReader3D::readFloats(document, *source.weights);
    }

    try {
        return lighting3d::LightProbeGrid3D::check({.size = source.size, .blendDistance = source.blendDistance, .probes = lighting3d::LightProbes3D(std::move(options))});
    } catch (const std::invalid_argument& error) {
        throw gltf::GltfReadError3D(gltf::GltfReadError3D::Problem::InvalidLight, std::format("The light probes of node {} of the glTF file \"{}\" do not load. {}", node, document.file, error.what()));
    }
}

std::vector<ModelData3D::Reflections> GltfProbes3D::readReflections(const gltf::GltfDocument3D& document, const graphics::ImageDecoders& decoders, std::vector<ModelData3D::Texture>& textures, std::vector<ModelData3D::Node>& nodes) {
    std::vector<ModelData3D::Reflections> reflections;
    for (std::size_t node = 0; node < document.nodes.size(); ++node) {
        const std::optional<gltf::GltfNode3D::ReflectionProbe>& source = document.nodes[node].reflectionProbe;
        if (!source) {
            continue;
        }

        try {
            nodes[node].reflectionProbe = lighting3d::ReflectionProbe3D::check({.size = source->size, .captureOffset = source->captureOffset, .blendDistance = source->blendDistance, .resolution = source->resolution, .turnsEnvironment = true});
        } catch (const std::invalid_argument& error) {
            throw gltf::GltfReadError3D(gltf::GltfReadError3D::Problem::InvalidLight, std::format("The reflection probe of node {} of the glTF file \"{}\" does not load. {}", node, document.file, error.what()));
        }

        reflections.push_back({.node = node, .faces = GltfEnvironment3D::readFaces(document, decoders, source->faces, source->resolution, textures), .intensity = source->intensity, .resolution = source->resolution});
    }

    return reflections;
}

} // namespace haylen::graphics3d
