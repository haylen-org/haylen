#include "model/ImpostorFile.hpp"

#include <array>
#include <bit>

#include "haylen/3d/gltf/GltfWriter3D.hpp"

namespace haylen::tools::model {

std::vector<std::uint8_t> ImpostorFile::encode(const gltf::GltfDocument3D& source, const Content& content) {
    ImpostorFile file(source);
    file.addMesh(content);
    file.addMaterial(content);
    file.document.buffers.front().byteLength = file.document.buffers.front().data.size();
    return gltf::GltfWriter3D::write(file.document);
}

ImpostorFile::ImpostorFile(const gltf::GltfDocument3D& source) {
    document.asset = {.version = "2.0", .generator = "Haylen", .copyright = source.asset.copyright, .extensions = source.asset.extensions};
    document.xmpPackets = source.xmpPackets;
    document.extensionsRequired.emplace_back("HAYLEN_impostor");
    document.buffers.emplace_back();
    document.samplers.push_back({.magFilter = gltf::GltfSampler3D::Filter::Linear, .minFilter = gltf::GltfSampler3D::Filter::LinearMipmapLinear, .wrapS = gltf::GltfSampler3D::Wrap::ClampToEdge, .wrapT = gltf::GltfSampler3D::Wrap::ClampToEdge});
}

// The corners of the quad are corners of the box, so whatever measures the mesh finds the box of the model, while the surface shader stands the quad before the eye.
void ImpostorFile::addMesh(const Content& content) {
    const math::Vec3 low = content.box.min;
    const math::Vec3 high = content.box.max;
    const std::array<float, 12> positions{low.x, low.y, low.z, high.x, low.y, high.z, high.x, high.y, high.z, low.x, high.y, low.z};
    static constexpr std::array<float, 12> kNormals{0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 1.0F};
    static constexpr std::array<float, 8> kCoordinates{0.0F, 1.0F, 1.0F, 1.0F, 1.0F, 0.0F, 0.0F, 0.0F};
    static constexpr std::array<std::uint8_t, 12> kIndices{0, 0, 1, 0, 2, 0, 0, 0, 2, 0, 3, 0};

    gltf::GltfMesh3D::Primitive primitive;
    primitive.attributes = {{.name = "NORMAL", .accessor = addAccessor(kNormals, gltf::GltfAccessor3D::Type::Vec3)}, {.name = "POSITION", .accessor = addAccessor(positions, gltf::GltfAccessor3D::Type::Vec3)}, {.name = "TEXCOORD_0", .accessor = addAccessor(kCoordinates, gltf::GltfAccessor3D::Type::Vec2)}};
    gltf::GltfAccessor3D& corners = document.accessors[primitive.attributes[1].accessor];
    corners.min = {low.x, low.y, low.z};
    corners.max = {high.x, high.y, high.z};
    primitive.indices = document.accessors.size();
    document.accessors.push_back({.bufferView = addView(kIndices), .componentType = gltf::GltfAccessor3D::ComponentType::UnsignedShort, .count = kIndices.size() / 2});
    primitive.material = 0;

    gltf::GltfMesh3D& mesh = document.meshes.emplace_back();
    mesh.name = content.name;
    mesh.primitives.push_back(std::move(primitive));
    gltf::GltfNode3D& node = document.nodes.emplace_back();
    node.name = content.name;
    node.mesh = 0;
    gltf::GltfScene3D& scene = document.scenes.emplace_back();
    scene.nodes = {0};
    document.scene = 0;
}

void ImpostorFile::addMaterial(const Content& content) {
    gltf::GltfMaterial3D material;
    material.name = content.name;
    material.alphaMode = gltf::GltfMaterial3D::AlphaMode::Mask;
    material.doubleSided = true;
    material.unlit = content.unlit;
    material.baseColorTexture = addTexture("colors", content.colors);
    material.impostor = {.views = content.views, .hemisphere = content.hemisphere, .center = content.box.getCenter(), .radius = content.radius, .normalDepthTexture = addTexture("normals", content.normals)};
    if (!content.unlit) {
        material.metallicRoughnessTexture = addTexture("surfaces", content.surfaces);
        material.occlusionTexture = material.metallicRoughnessTexture;
    }

    if (content.emissions) {
        material.emissiveFactor = {1.0F, 1.0F, 1.0F};
        material.emissiveStrength = content.emissionStrength;
        material.emissiveTexture = addTexture("emissions", *content.emissions);
    }

    document.materials.push_back(std::move(material));
}

std::size_t ImpostorFile::addAccessor(std::span<const float> values, gltf::GltfAccessor3D::Type type) {
    std::vector<std::uint8_t> bytes;
    bytes.reserve(values.size_bytes());
    for (const float value : values) {
        const auto word = std::bit_cast<std::uint32_t>(value);
        for (std::uint32_t shift = 0; shift < 32; shift += 8) {
            bytes.push_back(static_cast<std::uint8_t>((word >> shift) & 0xFFU));
        }
    }

    document.accessors.push_back({.bufferView = addView(bytes), .count = values.size() / gltf::GltfAccessor3D::getComponentCount(type), .type = type});
    return document.accessors.size() - 1;
}

gltf::GltfMaterial3D::TextureInfo ImpostorFile::addTexture(const std::string& name, const graphics::Image& image) {
    gltf::GltfImage3D& held = document.images.emplace_back();
    held.name = name;
    held.bufferView = addView(image.encodePng());
    held.mimeType = "image/png";
    gltf::GltfTexture3D& texture = document.textures.emplace_back();
    texture.sampler = 0;
    texture.source = document.images.size() - 1;
    return {.index = document.textures.size() - 1};
}

std::size_t ImpostorFile::addView(std::span<const std::uint8_t> bytes) {
    std::vector<std::uint8_t>& data = document.buffers.front().data;
    data.resize((data.size() + 3) / 4 * 4);
    gltf::GltfBufferView3D& view = document.bufferViews.emplace_back();
    view.byteOffset = data.size();
    view.byteLength = bytes.size();
    data.insert(data.end(), bytes.begin(), bytes.end());
    return document.bufferViews.size() - 1;
}

} // namespace haylen::tools::model
