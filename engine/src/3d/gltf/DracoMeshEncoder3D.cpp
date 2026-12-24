#include "3d/gltf/DracoMeshEncoder3D.hpp"

#include <draco/compression/config/encoder_options.h>
#include <draco/compression/mesh/mesh_edgebreaker_encoder.h>
#include <draco/compression/mesh/mesh_sequential_encoder.h>
#include <draco/mesh/mesh.h>

#include <array>
#include <cstddef>
#include <memory>
#include <stdexcept>

#include "3d/gltf/AccessorView3D.hpp"

namespace haylen::gltf {

DracoEncoder3D::Encoded DracoMeshEncoder3D::encode(const GltfDocument3D& document, const GltfMesh3D::Primitive& primitive) const {
    draco::Mesh mesh;
    mesh.set_num_points(static_cast<std::uint32_t>(document.accessors.at(*primitive.findAttribute("POSITION")).count));
    for (const GltfMesh3D::Attribute& attribute : primitive.attributes) {
        addAttribute(mesh, document, attribute);
    }

    addTriangles(mesh, document, *primitive.indices);

    // The method that walks along the edges of the triangles compresses best and gives the vertices an order of its own. It takes no mesh whose every triangle has no area.
    draco::EncoderBuffer buffer;
    std::unique_ptr<draco::MeshEncoder> encoder;
    bool compressed = false;
    if (primitive.targets.empty() && mesh.DeduplicateAttributeValues()) {
        mesh.DeduplicatePointIds();
        encoder = std::make_unique<draco::MeshEdgebreakerEncoder>();
        compressed = compress(*encoder, mesh, primitive, buffer);
    }

    if (!compressed) {
        buffer.Clear();
        encoder = std::make_unique<draco::MeshSequentialEncoder>();
        compressed = compress(*encoder, mesh, primitive, buffer);
    }

    if (!compressed) {
        throw std::runtime_error("Draco does not compress the triangles of an exported model. Export it with \"meshopt\" in the option \"compress\".");
    }

    return {.bytes = {buffer.data(), buffer.data() + buffer.size()}, .vertexCount = encoder->num_encoded_points(), .indexCount = encoder->num_encoded_faces() * 3};
}

void DracoMeshEncoder3D::addAttribute(draco::Mesh& mesh, const GltfDocument3D& document, const GltfMesh3D::Attribute& attribute) {
    const GltfAccessor3D& accessor = document.accessors.at(attribute.accessor);
    const std::string_view name = attribute.name;
    draco::GeometryAttribute::Type type = draco::GeometryAttribute::GENERIC;
    if (name == "POSITION") {
        type = draco::GeometryAttribute::POSITION;
    } else if (name == "NORMAL") {
        type = draco::GeometryAttribute::NORMAL;
    } else if (name.starts_with("TEXCOORD_")) {
        type = draco::GeometryAttribute::TEX_COORD;
    } else if (name.starts_with("COLOR_")) {
        type = draco::GeometryAttribute::COLOR;
    }

    // clang-format off
    const auto add = [&]<typename T>(draco::DataType values, T) {
        draco::GeometryAttribute description;
        description.Init(type, nullptr, static_cast<std::uint8_t>(accessor.getComponentCount()), values, accessor.normalized, static_cast<std::int64_t>(accessor.getElementSize()), 0);
        const int id = mesh.AddAttribute(description, true, mesh.num_points());
        setValues<T>(*mesh.attribute(id), document, attribute.accessor);
    };
    // clang-format on
    switch (accessor.componentType) {
    case GltfAccessor3D::ComponentType::Byte:
        add(draco::DT_INT8, std::int8_t{});
        break;
    case GltfAccessor3D::ComponentType::UnsignedByte:
        add(draco::DT_UINT8, std::uint8_t{});
        break;
    case GltfAccessor3D::ComponentType::Short:
        add(draco::DT_INT16, std::int16_t{});
        break;
    case GltfAccessor3D::ComponentType::UnsignedShort:
        add(draco::DT_UINT16, std::uint16_t{});
        break;
    case GltfAccessor3D::ComponentType::UnsignedInt:
        add(draco::DT_UINT32, std::uint32_t{});
        break;
    case GltfAccessor3D::ComponentType::Float:
        add(draco::DT_FLOAT32, float{});
        break;
    case GltfAccessor3D::ComponentType::Double:
        add(draco::DT_FLOAT64, double{});
        break;
    }
}

template <typename T> void DracoMeshEncoder3D::setValues(draco::PointAttribute& target, const GltfDocument3D& document, std::size_t accessor) {
    const AccessorView3D view(document, accessor);
    std::array<T, AccessorView3D::kMaxComponents> element{};
    // clang-format off
    view.forEach([&](std::uint64_t vertex, const std::array<double, AccessorView3D::kMaxComponents>& values) {
        for (std::size_t component = 0; component < view.getComponents(); ++component) {
            element[component] = static_cast<T>(values[component]);
        }

        target.SetAttributeValue(draco::AttributeValueIndex(static_cast<std::uint32_t>(vertex)), element.data());
    });
    // clang-format on
}

void DracoMeshEncoder3D::addTriangles(draco::Mesh& mesh, const GltfDocument3D& document, std::size_t indices) {
    const AccessorView3D view(document, indices);
    mesh.SetNumFaces(static_cast<std::size_t>(view.getCount() / 3));
    draco::Mesh::Face face;
    // clang-format off
    view.forEach([&](std::uint64_t index, const std::array<double, AccessorView3D::kMaxComponents>& values) {
        face[static_cast<std::size_t>(index % 3)] = draco::PointIndex(static_cast<std::uint32_t>(values[0]));
        if (index % 3 == 2) {
            mesh.SetFace(draco::FaceIndex(static_cast<std::uint32_t>(index / 3)), face);
        }
    });
    // clang-format on
}

bool DracoMeshEncoder3D::compress(draco::MeshEncoder& encoder, const draco::Mesh& mesh, const GltfMesh3D::Primitive& primitive, draco::EncoderBuffer& buffer) {
    draco::EncoderOptions options = draco::EncoderOptions::CreateDefaultOptions();
    options.SetSpeed(kSpeed, kSpeed);
    options.SetGlobalBool("compress_connectivity", true);
    options.SetGlobalBool("store_number_of_encoded_points", true);
    options.SetGlobalBool("store_number_of_encoded_faces", true);
    for (std::size_t attribute = 0; attribute < primitive.attributes.size(); ++attribute) {
        options.SetAttributeInt(static_cast<int>(attribute), "quantization_bits", getBits(primitive.attributes[attribute].name));
    }

    encoder.SetMesh(mesh);
    return encoder.Encode(options, &buffer).ok();
}

int DracoMeshEncoder3D::getBits(std::string_view attribute) noexcept {
    if (attribute == "POSITION") {
        return kPositionBits;
    }

    return attribute == "NORMAL" ? kNormalBits : kFloatBits;
}

} // namespace haylen::gltf
