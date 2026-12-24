#include "3d/graphics/ModelMeter3D.hpp"

#include <algorithm>
#include <optional>
#include <string>
#include <vector>

namespace haylen::graphics3d {

ModelMeter3D::ModelMeter3D(const gltf::GltfDocument3D& source, const gltf::GltfLimits3D& limits) : document(source), mostNodes(limits.maxObjects), diagnostics(source.file), values(limits, diagnostics) {}

// A primitive without normals gives each corner a vertex of its own, and a strip or a fan names up to three corners for each index.
void ModelMeter3D::takeMesh(std::size_t mesh) {
    for (const gltf::GltfMesh3D::Primitive& primitive : document.meshes.at(mesh).primitives) {
        values.take(document.variants.size(), sizeof(std::optional<std::size_t>));
        const std::optional<std::size_t> positions = primitive.findAttribute("POSITION");
        if (!positions) {
            continue;
        }

        const std::uint64_t vertices = document.accessors.at(*positions).count;
        const std::uint64_t indices = primitive.indices ? document.accessors.at(*primitive.indices).count : vertices;
        const std::uint64_t corners = primitive.mode == gltf::GltfMesh3D::Primitive::Mode::Triangles ? indices : indices * 3;
        const std::uint64_t drawn = primitive.findAttribute("NORMAL") ? std::min(vertices, corners) : corners;
        values.take(corners, sizeof(std::uint32_t));
        for (const gltf::GltfMesh3D::Attribute& attribute : primitive.attributes) {
            takeAccessor(attribute.accessor, drawn);
        }

        for (const std::vector<gltf::GltfMesh3D::Attribute>& target : primitive.targets) {
            for (const gltf::GltfMesh3D::Attribute& attribute : target) {
                takeAccessor(attribute.accessor, drawn);
            }
        }
    }
}

void ModelMeter3D::takeAnimation(std::size_t animation) {
    const gltf::GltfAnimation3D& source = document.animations.at(animation);
    for (const gltf::GltfAnimation3D::Channel& channel : source.channels) {
        const gltf::GltfAnimation3D::Sampler& sampler = source.samplers.at(channel.sampler);
        takeAccessor(sampler.input, document.accessors.at(sampler.input).count);
        takeAccessor(sampler.output, document.accessors.at(sampler.output).count);
    }
}

void ModelMeter3D::takeSkin(std::size_t skin) {
    values.take(document.skins.at(skin).joints.size(), kMatrixBytes);
}

void ModelMeter3D::takeCopies(std::size_t node) {
    const std::vector<gltf::GltfMesh3D::Attribute>& attributes = document.nodes.at(node).instanceAttributes;
    if (!attributes.empty()) {
        values.take(document.accessors.at(attributes.front().accessor).count, kMatrixBytes);
    }
}

void ModelMeter3D::checkNodes(std::size_t count) const {
    if (count > mostNodes) {
        diagnostics.exceed("maxObjects", mostNodes, "gives too many nodes the clouds of points and the gaussian splats of their meshes, each of which takes a node of its own");
    }
}

void ModelMeter3D::takeAccessor(std::size_t accessor, std::uint64_t count) {
    values.take(count, document.accessors.at(accessor).getComponentCount() * sizeof(float));
}

} // namespace haylen::graphics3d
