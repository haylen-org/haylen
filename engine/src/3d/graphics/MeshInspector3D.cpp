#include "3d/graphics/MeshInspector3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <format>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/Parameters3D.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/ShaderValues.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

void MeshInspector3D::addEntries(const Mesh3D& mesh, std::span<const Material3D> materials, debug::Inspector::Writer& entries) {
    if (!entries.isFull()) {
        debug::Inspector::appendCount(entries.add(kMesh, kMesh, true).value, mesh.getIndexCount() / 3, "triangle", "triangles");
    }

    if (!entries.isFull()) {
        debug::Inspector::appendCount(entries.add(kMaterials, kMaterials, true).value, materials.size(), "material", "materials");
    }
}

bool MeshInspector3D::list(const Mesh3D& mesh, std::span<const Material3D> materials, std::span<const std::string> path, debug::Inspector::Listing& listing) {
    debug::Inspector::Writer entries(listing);
    if (path.front() == kMesh) {
        if (path.size() == 1) {
            listMesh(mesh, entries);
        } else if (path.size() == 2 && path[1] == kAttributes) {
            listAttributes(mesh, entries);
        } else if (path.size() == 2 && path[1] == kSubmeshes) {
            listSubmeshes(mesh, entries);
        } else if (path.size() == 2 && path[1] == kLevels) {
            listLevels(mesh, entries);
        } else {
            return false;
        }

        return true;
    }

    if (path.size() == 1) {
        listMaterials(materials, entries);
        return true;
    }

    const std::size_t place = readPlace(path[1], materials.size());
    if (place == materials.size()) {
        return false;
    }

    const Material3D& shown = materials[place];
    if (path.size() == 2) {
        entries.add(kTextures, kTextures, true);
        if (shown.hasShader()) {
            debug::Inspector::appendText(entries.add(kUniforms, kUniforms, true).value, shown.getValuedShader().getName(), debug::Inspector::kMaxValueText);
        }

        properties.list(material, [this, &shown](const core::TypeDescriptor::Property& property) { return material.read(&shown, property); }, entries);
        return true;
    }

    if (path.size() == 3 && path[2] == kTextures) {
        listTextures(shown, entries);
        return true;
    }

    if (path.size() == 3 && path[2] == kUniforms && shown.hasShader()) {
        listUniforms(shown, entries);
        return true;
    }

    return false;
}

// A material is a handle, so the edit reaches every instance that draws with it.
bool MeshInspector3D::set(std::span<const Material3D> materials, std::span<const std::string> path, std::string_view text) const {
    const std::size_t place = path.size() > 2 && path.front() == kMaterials ? readPlace(path[1], materials.size()) : materials.size();
    if (place == materials.size()) {
        return false;
    }

    Material3D shown = materials[place];
    if (path.size() == 3) {
        const core::TypeDescriptor::Property& property = debug::PropertyInspector::find(material, path[2]);
        material.write(&shown, property, debug::PropertyInspector::read(property, text));
        return true;
    }

    const graphics::Shader::Uniform* uniform = path.size() == 4 && path[2] == kUniforms && shown.hasShader() ? shown.getValuedShader().findUniform(path[3]) : nullptr;
    if (uniform == nullptr) {
        return false;
    }

    setUniform(shown, *uniform, text);
    return true;
}

void MeshInspector3D::addCount(debug::Inspector::Writer& entries, std::string_view key, std::size_t count) {
    debug::Inspector::appendInteger(entries.add(key, "integer", false).value, static_cast<std::int64_t>(count));
}

void MeshInspector3D::addFlag(debug::Inspector::Writer& entries, std::string_view key, bool value) {
    entries.add(key, "boolean", false).value = value ? "true" : "false";
}

void MeshInspector3D::addText(debug::Inspector::Writer& entries, std::string_view key, std::string_view text) {
    entries.add(key, "string", false).value = text;
}

debug::Inspector::Entry& MeshInspector3D::addNumbered(debug::Inspector::Writer& entries, std::size_t place, std::string_view type, bool expandable) {
    std::string key;
    debug::Inspector::appendInteger(key, static_cast<std::int64_t>(place) + 1);
    return entries.add(key, type, expandable);
}

void MeshInspector3D::listMesh(const Mesh3D& mesh, debug::Inspector::Writer& entries) {
    debug::Inspector::appendCount(entries.add(kAttributes, kAttributes, true).value, mesh.getAttributes().size(), "attribute", "attributes");
    debug::Inspector::appendCount(entries.add(kSubmeshes, kSubmeshes, true).value, mesh.getSubmeshes().size(), "submesh", "submeshes");
    if (!mesh.getLods().empty()) {
        debug::Inspector::appendCount(entries.add(kLevels, kLevels, true).value, mesh.getLods().size(), "level", "levels");
    }

    addCount(entries, "vertices", mesh.getVertexCount());
    addCount(entries, "indices", mesh.getIndexCount());
    addCount(entries, "triangles", mesh.getIndexCount() / 3);
    addText(entries, "indexType", core::EnumNames<gpu::Device::IndexType>::name(mesh.getIndexType()));
    addText(entries, "layout", core::EnumNames<Mesh3D::Layout>::name(mesh.getLayout()));
    addFlag(entries, "dynamic", mesh.isDynamic());
    addFlag(entries, "pickable", mesh.isPickable());
    if (mesh.isSkinned()) {
        addCount(entries, "joints", mesh.getDeformation().jointCount);
        addCount(entries, "influences", mesh.getDeformation().influenceCount);
    }

    if (mesh.hasMorphTargets()) {
        addCount(entries, "morphTargets", mesh.getDeformation().morphTargetCount);
    }

    const math::Vec3 center = mesh.getBox().getCenter();
    const math::Vec3 size = mesh.getBox().getSize();
    debug::Inspector::Entry& middle = entries.add("center", "vec3", false);
    debug::Inspector::appendTuple(middle.value, std::array{center.x, center.y, center.z});
    middle.metadata.unit = "meters";
    debug::Inspector::Entry& extent = entries.add("size", "vec3", false);
    debug::Inspector::appendTuple(extent.value, std::array{size.x, size.y, size.z});
    extent.metadata.unit = "meters";
}

// Each attribute tells where it lies, so a person who packs a mesh sees what every vertex costs.
void MeshInspector3D::listAttributes(const Mesh3D& mesh, debug::Inspector::Writer& entries) {
    for (const Mesh3D::Attribute& attribute : mesh.getAttributes()) {
        const int stride = mesh.getStrides()[static_cast<std::size_t>(attribute.buffer)];
        addText(entries, core::EnumNames<MeshData3D::Semantic>::name(attribute.semantic), std::format("{} bytes at byte {} of the {} of buffer {}", gpu::Device::getSize(attribute.format), attribute.offset, stride, attribute.buffer + 1));
    }
}

void MeshInspector3D::listSubmeshes(const Mesh3D& mesh, debug::Inspector::Writer& entries) {
    const std::span<const MeshData3D::Submesh> submeshes = mesh.getSubmeshes();
    for (std::size_t place = 0; place < submeshes.size() && !entries.isFull(); ++place) {
        const MeshData3D::Submesh& submesh = submeshes[place];
        std::string& value = addNumbered(entries, place, "submesh", false).value;
        debug::Inspector::appendCount(value, submesh.indexCount / 3, "triangle", "triangles");
        value += " of material ";
        debug::Inspector::appendInteger(value, static_cast<std::int64_t>(submesh.material) + 1);
    }
}

void MeshInspector3D::listLevels(const Mesh3D& mesh, debug::Inspector::Writer& entries) {
    const std::span<const MeshData3D::Lod> levels = mesh.getLods();
    for (std::size_t place = 0; place < levels.size() && !entries.isFull(); ++place) {
        std::size_t indices = 0;
        for (const MeshData3D::Submesh& submesh : levels[place].submeshes) {
            indices += submesh.indexCount;
        }

        std::string& value = addNumbered(entries, place, "level", false).value;
        debug::Inspector::appendCount(value, indices / 3, "triangle", "triangles");
        value += " below ";
        debug::Inspector::appendNumber(value, levels[place].screenSize);
        value += " of the narrower side of the view";
    }
}

void MeshInspector3D::listMaterials(std::span<const Material3D> materials, debug::Inspector::Writer& entries) {
    for (std::size_t place = 0; place < materials.size() && !entries.isFull(); ++place) {
        const Material3D& shown = materials[place];
        const std::string_view model = core::EnumNames<Material3D::Model>::name(shown.getOptions().model);
        const std::string_view name = shown.hasShader() ? std::string_view(shown.getValuedShader().getName()) : model;
        debug::Inspector::appendText(addNumbered(entries, place, "material", true).value, name, debug::Inspector::kMaxValueText);
    }
}

void MeshInspector3D::listTextures(const Material3D& shown, debug::Inspector::Writer& entries) {
    const Material3D::Options& options = shown.getOptions();
    addTexture(entries, "baseColorTexture", options.baseColorTexture);
    addTexture(entries, "metallicRoughnessTexture", options.metallicRoughnessTexture);
    addTexture(entries, "normalTexture", options.normalTexture);
    addTexture(entries, "occlusionTexture", options.occlusionTexture);
    addTexture(entries, "emissiveTexture", options.emissiveTexture);
    addTexture(entries, "matcapTexture", options.matcapTexture);
    addTexture(entries, "mapTexture", options.mapTexture);
    if (!shown.hasShader()) {
        return;
    }

    for (const graphics::Shader::TextureSlot& slot : shown.getValuedShader().getTextures()) {
        if (!entries.isFull()) {
            addTexture(entries, slot.name, shown.getTexture(slot.name));
        }
    }
}

// Only the textures that the material holds list, since a material without a texture has a slot for each of them.
void MeshInspector3D::addTexture(debug::Inspector::Writer& entries, std::string_view key, const graphics::Texture& texture) {
    if (!texture.isValid()) {
        return;
    }

    debug::Inspector::Entry& entry = entries.add(key, "texture", false);
    const std::string_view format = core::EnumNames<gpu::Device::PixelFormat>::name(texture.getFormat());
    entry.value = std::format("{} x {} {}", texture.getWidth(), texture.getHeight(), format);
    debug::Inspector::appendText(entry.metadata.hint, texture.getLabel(), debug::Inspector::kMaxValueText);
}

void MeshInspector3D::listUniforms(const Material3D& shown, debug::Inspector::Writer& entries) {
    const graphics::Shader& shader = shown.getValuedShader();
    for (const graphics::Shader::Uniform& uniform : shader.getUniforms()) {
        if (entries.isFull()) {
            return;
        }

        if (!isOwn(shader, uniform)) {
            continue;
        }

        const std::vector<float> numbers = shown.get(uniform.name);
        const std::string_view type = getTypeName(shader, uniform);
        debug::Inspector::Entry& entry = entries.add(uniform.name, type.empty() ? std::string_view("list") : type, false);
        entry.editable = !type.empty();
        const graphics::Shader::Property* property = shader.findProperty(uniform.name);
        if (property != nullptr) {
            entry.metadata.group = property->group;
            entry.metadata.unit = property->unit;
            entry.metadata.options = property->options;
            if (property->range) {
                entry.metadata.range = core::TypeDescriptor::Range{.min = property->range->minimum, .max = property->range->maximum};
            }
        }

        if (type.empty()) {
            debug::Inspector::appendCount(entry.value, numbers.size(), "number", "numbers");
        } else if (type == "enum") {
            const float number = numbers.front();
            const bool named = number >= 0.0F && number < static_cast<float>(property->options.size());
            entry.value = named ? property->options[static_cast<std::size_t>(number)] : std::string();
        } else if (numbers.size() == 1) {
            debug::Inspector::appendNumber(entry.value, numbers.front());
        } else if (type == "color") {
            debug::Inspector::appendTuple(entry.value, std::array{numbers[0], numbers[1], numbers[2], numbers.size() == 4 ? numbers[3] : 1.0F});
        } else {
            debug::Inspector::appendTuple(entry.value, numbers);
        }
    }
}

void MeshInspector3D::setUniform(Material3D& shown, const graphics::Shader::Uniform& uniform, std::string_view text) {
    const graphics::Shader& shader = shown.getValuedShader();
    const std::string_view type = getTypeName(shader, uniform);
    if (type.empty() || !isOwn(shader, uniform)) {
        throw std::invalid_argument(std::format("The uniform \"{}\" cannot be edited in the inspector.", uniform.name));
    }

    if (type == "enum") {
        const std::vector<std::string>& options = shader.findProperty(uniform.name)->options;
        const auto found = std::ranges::find(options, text);
        if (found == options.end()) {
            throw std::invalid_argument(std::format("The uniform \"{}\" has no value named \"{}\".", uniform.name, text));
        }

        shown.set(uniform.name, static_cast<float>(found - options.begin()));
        return;
    }

    if (type == "color") {
        if (const std::optional<math::Color> color = text.starts_with('#') ? math::Color::parse(text) : std::nullopt) {
            shown.set(uniform.name, *color);
            return;
        }
    }

    std::array<float, 4> numbers{};
    const std::size_t count = type == "color" ? numbers.size() : graphics::ShaderValues::getCount(uniform);
    if (!debug::Inspector::readNumbers(text, std::span(numbers).first(count))) {
        throw std::invalid_argument(std::format("The uniform \"{}\" takes {} {}, not \"{}\".", uniform.name, count, count == 1 ? "number" : "numbers apart by commas", text));
    }

    using Type = graphics::Shader::UniformType;
    const bool whole = uniform.type == Type::Int || uniform.type == Type::IVec2 || uniform.type == Type::IVec3 || uniform.type == Type::IVec4;
    if (whole && !std::ranges::all_of(numbers, [](float number) { return number == std::trunc(number); })) {
        throw std::invalid_argument(std::format("The uniform \"{}\" takes {}, not \"{}\".", uniform.name, count == 1 ? "a whole number" : "whole numbers apart by commas", text));
    }

    if (type == "color") {
        shown.set(uniform.name, math::Color{numbers[0], numbers[1], numbers[2], numbers[3]});
    } else {
        shown.set(uniform.name, std::span<const float>(numbers).first(count));
    }
}

bool MeshInspector3D::isOwn(const graphics::Shader& shader, const graphics::Shader::Uniform& uniform) {
    return !Parameters3D::findPlace(shader.getBlocks()[uniform.block]);
}

bool MeshInspector3D::isColor(const graphics::Shader& shader, const graphics::Shader::Uniform& uniform) {
    const graphics::Shader::Property* property = shader.findProperty(uniform.name);
    return property != nullptr && property->color;
}

std::string_view MeshInspector3D::getTypeName(const graphics::Shader& shader, const graphics::Shader::Uniform& uniform) {
    using Type = graphics::Shader::UniformType;
    if (uniform.count != 1) {
        return {};
    }

    switch (uniform.type) {
    case Type::Float:
        return "number";
    case Type::Int: {
        const graphics::Shader::Property* property = shader.findProperty(uniform.name);
        return property != nullptr && !property->options.empty() ? "enum" : "integer";
    }
    case Type::Vec2:
    case Type::IVec2:
        return "vec2";
    case Type::Vec3:
        return isColor(shader, uniform) ? "color" : "vec3";
    case Type::IVec3:
        return "vec3";
    case Type::Vec4:
        return isColor(shader, uniform) ? "color" : "vec4";
    case Type::IVec4:
        return "vec4";
    case Type::Mat4:
        break;
    }

    return {};
}

std::size_t MeshInspector3D::readPlace(std::string_view key, std::size_t size) noexcept {
    const std::uint32_t number = debug::Inspector::readIndex(key).value_or(0);
    return number >= 1 && number <= size ? number - 1 : size;
}

} // namespace haylen::graphics3d
