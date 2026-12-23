#include "model/ModelSurfaces.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>

#include "3d/graphics/GltfPixels3D.hpp"
#include "3d/graphics/ModelShape3D.hpp"
#include "haylen/graphics/ImageDecoders.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::tools::model {

ModelSurfaces::ModelSurfaces(const gltf::Document& source, const graphics3d::ModelData3D& model, std::string_view node) : document(source) {
    const graphics3d::ModelShape3D shape(model, node);
    mesh = shape.join(false);
    const std::vector<std::optional<std::size_t>> materials = shape.joinSlots(mesh);
    collectTriangles();
    if (triangles.empty()) {
        throw std::invalid_argument(std::format("The model \"{}\" shows no triangle to bake. Name a node that shows a mesh.", document.file));
    }

    for (const std::optional<std::size_t>& material : materials) {
        slots.push_back(readSlot(model, material));
    }

    unlit = std::ranges::all_of(slots, [](const Slot& slot) { return slot.options.model == graphics3d::Material3D::Model::Unlit; });
    if (unlit) {
        return;
    }

    // The part of a lit model that takes no light gives its base color off as light of its own.
    for (const Slot& slot : slots) {
        const bool plain = slot.options.model == graphics3d::Material3D::Model::Unlit;
        const math::Color light = (plain ? slot.options.baseColor : slot.options.emissiveColor).getLinear();
        emissionStrength = std::max(emissionStrength, std::max({light.r, light.g, light.b}) * (plain ? 1.0F : slot.options.emissiveStrength));
    }
}

// The triangles of a part that a node hides lie in one point, so they show nothing and stretch no box.
void ModelSurfaces::collectTriangles() {
    std::optional<math::Box3D> held;
    for (const graphics3d::MeshData3D::Submesh& submesh : mesh.submeshes) {
        for (std::uint32_t index = submesh.firstIndex; index + 2 < submesh.firstIndex + submesh.indexCount; index += 3) {
            Triangle triangle{.vertices = {mesh.indices[index], mesh.indices[index + 1], mesh.indices[index + 2]}, .slot = submesh.material};
            const math::Vec3 first = mesh.positions[triangle.vertices[0]];
            const math::Vec3 second = mesh.positions[triangle.vertices[1]];
            const math::Vec3 third = mesh.positions[triangle.vertices[2]];
            if (first == second || second == third || third == first) {
                continue;
            }

            held = held.value_or(math::Box3D{first, first}).merged(first).merged(second).merged(third);
            for (std::size_t set = 0; set < triangle.coordinateAreas.size(); ++set) {
                const std::vector<math::Vec2>& coordinates = set == 0 ? mesh.uv0 : mesh.uv1;
                if (!coordinates.empty()) {
                    const math::Vec2 across = coordinates[triangle.vertices[1]] - coordinates[triangle.vertices[0]];
                    const math::Vec2 down = coordinates[triangle.vertices[2]] - coordinates[triangle.vertices[0]];
                    triangle.coordinateAreas[set] = std::abs(across.x * down.y - across.y * down.x) * 0.5F;
                }
            }

            triangles.push_back(triangle);
        }
    }

    if (!held) {
        return;
    }

    box = *held;
    for (const Triangle& triangle : triangles) {
        for (const std::uint32_t vertex : triangle.vertices) {
            radius = std::max(radius, (mesh.positions[vertex] - box.getCenter()).getLength());
        }
    }
}

ModelSurfaces::Slot ModelSurfaces::readSlot(const graphics3d::ModelData3D& model, std::optional<std::size_t> material) {
    if (!material) {
        return {.options = {.metallic = 1.0F, .roughness = 1.0F}};
    }

    Slot slot{.options = model.materials[*material].options};
    const graphics3d::Material3D::Options& options = slot.options;
    const gltf::Material& source = document.materials[*material];
    slot.baseColor = readMap(source.baseColorTexture, options.baseColorTransform, Content::Colors);
    if (options.model == graphics3d::Material3D::Model::Unlit) {
        return slot;
    }

    slot.metallicRoughness = readMap(source.metallicRoughnessTexture, options.metallicRoughnessTransform, Content::Values);
    slot.normal = readMap(source.normalTexture, options.normalTransform, Content::Directions);
    slot.occlusion = readMap(source.occlusionTexture, options.occlusionTransform, Content::Values);
    slot.emissive = readMap(source.emissiveTexture, options.emissiveTransform, Content::Colors);
    return slot;
}

// A texture without an image, such as one that a graph paints or a video plays, leaves the value of its material as it is.
std::optional<ModelSurfaces::Map> ModelSurfaces::readMap(const std::optional<gltf::Material::TextureInfo>& info, const graphics3d::Material3D::TextureTransform& transform, Content content) {
    if (!info) {
        return std::nullopt;
    }

    const gltf::Texture& texture = document.textures[info->index];
    const std::optional<std::size_t> image = texture.getImage();
    if (!image) {
        return std::nullopt;
    }

    Map map{.levels = &readImage(*image, content), .rows = transform.getRows(), .set = static_cast<std::size_t>(transform.texCoord)};
    if (texture.sampler) {
        map.wrapU = document.samplers[*texture.sampler].wrapS;
        map.wrapV = document.samplers[*texture.sampler].wrapT;
    }

    return map;
}

const TextureLevels& ModelSurfaces::readImage(std::size_t image, Content content) {
    const ImageKey key{image, content};
    const auto found = images.find(key);
    if (found != images.end()) {
        return found->second;
    }

    const graphics::ImageDecoders decoders;
    TextureLevels levels = TextureLevels::fromImage(graphics3d::GltfPixels3D::decode(document, image, decoders), content == Content::Colors);
    levels.shrink(kMaxImageSize, true, content == Content::Directions);
    return images.emplace(key, std::move(levels)).first->second;
}

bool ModelSurfaces::covers(const Point& point, float threshold) const {
    using AlphaMode = graphics3d::Material3D::AlphaMode;
    const Slot& slot = slots[triangles[point.triangle].slot];
    if (slot.options.alphaMode == AlphaMode::Opaque) {
        return true;
    }

    const float alpha = getBaseColor(slot, point)[3];
    return slot.options.alphaMode == AlphaMode::Mask ? alpha >= slot.options.alphaCutoff : alpha > threshold;
}

ModelSurfaces::Look ModelSurfaces::getLook(const Point& point) const {
    const Slot& slot = slots[triangles[point.triangle].slot];
    const graphics3d::Material3D::Options& options = slot.options;
    const std::array<float, 4> base = getBaseColor(slot, point);
    Look look{.color = {base[0], base[1], base[2]}, .normal = getNormal(slot, point)};
    if (options.model == graphics3d::Material3D::Model::Unlit) {
        if (!unlit) {
            look.emission = look.color;
            look.color = {};
        }

        return look;
    }

    look.surface = {1.0F, options.roughness, options.metallic};
    if (slot.metallicRoughness) {
        const std::array<float, 4> values = read(*slot.metallicRoughness, point);
        look.surface.y *= values[1];
        look.surface.z *= values[2];
    }

    if (slot.occlusion) {
        look.surface.x = 1.0F + options.occlusionStrength * (read(*slot.occlusion, point)[0] - 1.0F);
    }

    const math::Color light = options.emissiveColor.getLinear();
    look.emission = math::Vec3{light.r, light.g, light.b} * options.emissiveStrength;
    if (slot.emissive) {
        const std::array<float, 4> values = read(*slot.emissive, point);
        look.emission = look.emission * math::Vec3{values[0], values[1], values[2]};
    }

    return look;
}

std::array<float, 4> ModelSurfaces::getBaseColor(const Slot& slot, const Point& point) const {
    const math::Color factor = slot.options.baseColor.getLinear();
    std::array<float, 4> color{factor.r, factor.g, factor.b, factor.a};
    if (!mesh.colors.empty()) {
        const std::array<std::uint32_t, 3>& vertices = triangles[point.triangle].vertices;
        const math::Color& first = mesh.colors[vertices[0]];
        const math::Color& second = mesh.colors[vertices[1]];
        const math::Color& third = mesh.colors[vertices[2]];
        color[0] *= first.r * point.shares.x + second.r * point.shares.y + third.r * point.shares.z;
        color[1] *= first.g * point.shares.x + second.g * point.shares.y + third.g * point.shares.z;
        color[2] *= first.b * point.shares.x + second.b * point.shares.y + third.b * point.shares.z;
        color[3] *= first.a * point.shares.x + second.a * point.shares.y + third.a * point.shares.z;
    }

    if (slot.baseColor) {
        const std::array<float, 4> texel = read(*slot.baseColor, point);
        for (std::size_t channel = 0; channel < color.size(); ++channel) {
            color[channel] *= texel[channel];
        }
    }

    return color;
}

// The normal of the vertices turned toward the side that the view sees, tilted by the normal map in the frame that its texture coordinates give the triangle, as the surfaces of the engine tilt it.
math::Vec3 ModelSurfaces::getNormal(const Slot& slot, const Point& point) const {
    const std::array<std::uint32_t, 3>& vertices = triangles[point.triangle].vertices;
    const math::Vec3 across = mesh.positions[vertices[1]] - mesh.positions[vertices[0]];
    const math::Vec3 along = mesh.positions[vertices[2]] - mesh.positions[vertices[0]];
    math::Vec3 normal = math::Vec3::cross(across, along);
    if (!mesh.normals.empty()) {
        const math::Vec3 smooth = mesh.normals[vertices[0]] * point.shares.x + mesh.normals[vertices[1]] * point.shares.y + mesh.normals[vertices[2]] * point.shares.z;
        normal = smooth.getLength() > 1.0e-6F ? smooth : normal;
    }

    normal = normal.getNormalized() * (point.front ? 1.0F : -1.0F);
    if (!slot.normal) {
        return normal;
    }

    const math::Vec2 origin = getCoordinates(*slot.normal, vertices[0]);
    const math::Vec2 first = getCoordinates(*slot.normal, vertices[1]) - origin;
    const math::Vec2 second = getCoordinates(*slot.normal, vertices[2]) - origin;
    const float area = first.x * second.y - first.y * second.x;
    if (std::abs(area) < 1.0e-20F) {
        return normal;
    }

    const math::Vec3 rightward = (across * second.y - along * first.y) / area;
    const math::Vec3 upward = (across * second.x - along * first.x) / area;
    const math::Vec3 flat = rightward - normal * math::Vec3::dot(rightward, normal);
    if (flat.getLength() <= 0.0F) {
        return normal;
    }

    const math::Vec3 tangent = flat.getNormalized();
    const math::Vec3 side = math::Vec3::cross(normal, tangent);
    const math::Vec3 bitangent = math::Vec3::dot(side, upward) < 0.0F ? -side : side;
    const std::array<float, 4> texel = read(*slot.normal, point);
    const float scale = slot.options.normalScale;
    const math::Vec3 tilted = tangent * ((texel[0] * 2.0F - 1.0F) * scale) + bitangent * ((texel[1] * 2.0F - 1.0F) * scale) + normal * (texel[2] * 2.0F - 1.0F);
    return tilted.getLength() > 1.0e-6F ? tilted.getNormalized() : normal;
}

math::Vec2 ModelSurfaces::getCoordinates(const Map& map, std::size_t vertex) const {
    const std::vector<math::Vec2>& coordinates = map.set == 0 ? mesh.uv0 : mesh.uv1;
    const math::Vec2 place = coordinates.empty() ? math::Vec2{} : coordinates[vertex];
    return {map.rows[0][0] * place.x + map.rows[0][1] * place.y + map.rows[0][2], map.rows[1][0] * place.x + map.rows[1][1] * place.y + map.rows[1][2]};
}

std::array<float, 4> ModelSurfaces::read(const Map& map, const Point& point) const {
    const Triangle& triangle = triangles[point.triangle];
    const std::span<const TextureLevels::Level> levels = map.levels->getLevels();
    const float scale = std::abs(map.rows[0][0] * map.rows[1][1] - map.rows[0][1] * map.rows[1][0]);
    const float texels = triangle.coordinateAreas[map.set] * scale * static_cast<float>(levels.front().width) * static_cast<float>(levels.front().height);
    const float samples = std::max(point.samples, 1.0e-6F);

    // Each level holds a quarter of the texels of the one before it, and the nearest level in that measure answers.
    std::size_t chosen = 0;
    for (float share = 2.0F; chosen + 1 < levels.size() && texels >= samples * share; share *= 4.0F) {
        ++chosen;
    }

    const TextureLevels::Level& level = levels[chosen];

    const math::Vec2 place = getCoordinates(map, triangle.vertices[0]) * point.shares.x + getCoordinates(map, triangle.vertices[1]) * point.shares.y + getCoordinates(map, triangle.vertices[2]) * point.shares.z;
    const float across = place.x * static_cast<float>(level.width) - 0.5F;
    const float down = place.y * static_cast<float>(level.height) - 0.5F;
    const int column = static_cast<int>(std::floor(across));
    const int row = static_cast<int>(std::floor(down));
    const float right = across - std::floor(across);
    const float below = down - std::floor(down);
    const std::array<std::array<float, 4>, 4> corners{readTexel(map, level, column, row), readTexel(map, level, column + 1, row), readTexel(map, level, column, row + 1), readTexel(map, level, column + 1, row + 1)};
    std::array<float, 4> value{};
    for (std::size_t channel = 0; channel < value.size(); ++channel) {
        const float upper = std::lerp(corners[0][channel], corners[1][channel], right);
        const float lower = std::lerp(corners[2][channel], corners[3][channel], right);
        value[channel] = std::lerp(upper, lower, below);
    }

    return value;
}

std::array<float, 4> ModelSurfaces::readTexel(const Map& map, const TextureLevels::Level& level, int column, int row) const {
    const auto place = static_cast<std::size_t>(wrap(row, level.height, map.wrapV)) * static_cast<std::size_t>(level.width) + static_cast<std::size_t>(wrap(column, level.width, map.wrapU));
    const std::span<const float> values = std::span(level.values).subspan(place * 4, 4);
    return {values[0], values[1], values[2], values[3]};
}

int ModelSurfaces::wrap(int place, int size, gltf::Sampler::Wrap wrap) noexcept {
    if (wrap == gltf::Sampler::Wrap::ClampToEdge) {
        return std::clamp(place, 0, size - 1);
    }

    const int span = wrap == gltf::Sampler::Wrap::MirroredRepeat ? size * 2 : size;
    const int inside = (place % span + span) % span;
    return inside < size ? inside : span - 1 - inside;
}

} // namespace haylen::tools::model
