#include "model/MaterialShaderWriter.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <map>
#include <span>
#include <stdexcept>
#include <utility>

#include "3d/gltf/FormatNames3D.hpp"
#include "model/GltfRepacker.hpp"
#include "model/OutputFile.hpp"
#include "model/ProceduralGraphWriter.hpp"

namespace haylen::tools::model {

std::vector<MaterialShaderWriter::Material> MaterialShaderWriter::write(core::Json& json, const gltf::GltfDocument3D& document, const std::filesystem::path& output) {
    std::vector<Material> results;
    graphics3d::GltfTexturePrograms3D programs(document);
    for (std::size_t index = 0; index < document.materials.size(); ++index) {
        if (readsGraph(json["materials"][index])) {
            results.push_back(MaterialShaderWriter(json, document, programs, index).write(output));
        }
    }

    return results;
}

MaterialShaderWriter::MaterialShaderWriter(core::Json& target, const gltf::GltfDocument3D& source, graphics3d::GltfTexturePrograms3D& compiled, std::size_t place) : json(target), document(source), material(source.materials[place]), programs(compiled), result({.material = place}) {}

MaterialShaderWriter::Material MaterialShaderWriter::write(const std::filesystem::path& output) {
    result.kept = findReason();
    if (!result.kept.empty()) {
        return std::move(result);
    }

    try {
        writeSurface();
    } catch (const std::invalid_argument& failure) {
        result.kept = readReason(failure);
        return std::move(result);
    }

    if (!result.isCompiled) {
        return std::move(result);
    }

    const std::u8string file = output.filename().u8string();
    const std::string name = std::format("{}.material-{}", std::string(file.begin(), file.end()), result.material);
    const std::string text = made.builder.getGraph().getText();
    OutputFile::write(output.parent_path() / std::filesystem::path(std::u8string(name.begin(), name.end()) + u8".materialgraph"), {reinterpret_cast<const std::uint8_t*>(text.data()), text.size()});

    core::Json textures = core::Json::array();
    for (const ShaderGraphBuilder::Texture& texture : made.builder.getTextures()) {
        textures.push_back({{"name", texture.name}, {"color", texture.isColor}, {"texture", texture.info}});
    }

    const std::string extension(gltf::FormatNames3D::kMaterialShader);
    json["materials"][result.material]["extensions"][extension] = {{"uri", GltfRepacker::toUri(name + ".shader")}, {"textures", std::move(textures)}};
    GltfRepacker::markExtension(json, extension, false);
    for (const auto& [list, added] : {std::pair{"textures", &made.textures}, std::pair{"samplers", &made.samplers}}) {
        for (const core::Json& item : *added) {
            json[list].push_back(item);
        }
    }

    return std::move(result);
}

bool MaterialShaderWriter::readsGraph(const core::Json& value) {
    return value.is_structured() && ((value.is_object() && value.contains("KHR_texture_procedurals")) || std::ranges::any_of(value, &MaterialShaderWriter::readsGraph));
}

// The sentence of the reader and of the painter ends with a period, which the sentence of the tool brings itself.
std::string MaterialShaderWriter::readReason(const std::invalid_argument& failure) {
    std::string reason = failure.what();
    reason.erase(reason.find_last_not_of('.') + 1);
    return reason;
}

std::string MaterialShaderWriter::findReason() const {
    if (material.shader) {
        return "it has a surface shader already";
    }

    if (const std::string layer = findLayer(); !layer.empty()) {
        return std::format("it has {}, which no material graph draws", layer);
    }

    for (const auto* texture : {&material.baseColorTexture, &material.metallicRoughnessTexture, &material.normalTexture, &material.occlusionTexture, &material.emissiveTexture}) {
        const std::uint32_t set = texture->has_value() ? ((*texture)->transform ? (*texture)->transform->texCoord : std::nullopt).value_or((*texture)->texCoord) : 0;
        if (set != 0) {
            return std::format("it reads the set {} of texture coordinates, while a material graph reads the first alone", set);
        }
    }

    for (const char* part : {"animations", "extensions"}) {
        if (json.contains(part) && pointsAt(json[part], std::to_string(result.material))) {
            return "an animation or a behavior graph of the file changes it";
        }
    }

    return {};
}

std::string MaterialShaderWriter::findLayer() const {
    const std::array<std::pair<bool, const char*>, 11> layers{{
        {material.impostor.has_value(), "the views of an impostor"},
        {material.lightMap.has_value(), "a lightmap"},
        {material.clearcoat.has_value(), "a clear coat"},
        {material.specular.has_value(), "a specular layer"},
        {material.sheen.has_value(), "a sheen"},
        {material.iridescence.has_value(), "an iridescence"},
        {material.anisotropy.has_value(), "an anisotropy"},
        {material.transmission.has_value() || material.volume.has_value() || material.dispersion.has_value(), "a transmission or a volume"},
        {material.diffuseTransmission.has_value(), "a diffuse transmission"},
        {material.scatter.has_value(), "a scatter"},
        {material.retroreflection.has_value(), "a retroreflection"},
    }};
    for (const auto& [present, name] : layers) {
        if (present) {
            return name;
        }
    }

    return {};
}

// A pointer names the material by its place, or by a value that a behavior graph finds as it runs, which may be any material.
bool MaterialShaderWriter::pointsAt(const core::Json& value, std::string_view material) {
    constexpr std::string_view kList = "/materials/";
    if (value.is_string()) {
        const auto& pointer = value.get_ref<const std::string&>();
        if (!pointer.starts_with(kList)) {
            return false;
        }

        const std::string_view name = std::string_view(pointer).substr(kList.size());
        const std::string_view place = name.substr(0, name.find('/'));
        return place == material || place.starts_with('{');
    }

    return value.is_structured() && std::ranges::any_of(value, [material](const core::Json& item) { return pointsAt(item, material); });
}

// The values join as the shader of the materials of the engine joins them: the factors scale the textures, the vertex colors tint the base color and the strength of the occlusion blends it in.
void MaterialShaderWriter::writeSurface() {
    ShaderGraphBuilder& builder = made.builder;
    const core::Json& source = json["materials"][result.material];
    const core::Json metallicRoughness = source.value("pbrMetallicRoughness", core::Json::object());
    const auto& [red, green, blue, opacity] = material.baseColorFactor;
    const bool hasAlpha = material.alphaMode != gltf::GltfMaterial3D::AlphaMode::Opaque;
    // clang-format off
    const auto constant = [](float value) { return ShaderGraphBuilder::constant(value); };
    const auto scale = [this](const Value& value, const Value& factor, std::size_t lanes) { return made.builder.call("multiply", {value, factor}, lanes); };
    // clang-format on
    std::map<std::string, graphics3d::MaterialGraph3D::Input> inputs;
    Value color = scale(builder.readVertexColor(), ShaderGraphBuilder::constant({red, green, blue, opacity}, 4), 4);
    if (material.baseColorTexture) {
        color = scale(color, readSlot(material.baseColorTexture, metallicRoughness.value("baseColorTexture", core::Json()), true, "base color"), 4);
    }

    inputs.emplace(material.unlit ? "color" : "baseColor", ShaderGraphBuilder::writeInput(ShaderGraphBuilder::pick(color, 0, 3), 3));
    if (hasAlpha) {
        inputs.emplace("alpha", ShaderGraphBuilder::writeInput(ShaderGraphBuilder::pick(color, 3, 1), 1));
    }

    if (material.unlit) {
        static_cast<void>(builder.getGraph().addNode("unlit", {.inputs = std::move(inputs)}));
        return;
    }

    Value metallic = constant(material.metallicFactor);
    Value roughness = constant(material.roughnessFactor);
    if (material.metallicRoughnessTexture) {
        const Value texel = readSlot(material.metallicRoughnessTexture, metallicRoughness.value("metallicRoughnessTexture", core::Json()), false, "metallic and roughness");
        metallic = scale(ShaderGraphBuilder::pick(texel, 2, 1), metallic, 1);
        roughness = scale(ShaderGraphBuilder::pick(texel, 1, 1), roughness, 1);
    }

    inputs.emplace("metallic", ShaderGraphBuilder::writeInput(metallic, 1));
    inputs.emplace("roughness", ShaderGraphBuilder::writeInput(roughness, 1));
    if (material.occlusionTexture) {
        const Value texel = readSlot(material.occlusionTexture, source.value("occlusionTexture", core::Json()), false, "occlusion");
        inputs.emplace("occlusion", ShaderGraphBuilder::writeInput(builder.call("mix", {ShaderGraphBuilder::pick(texel, 0, 1), constant(1.0F), constant(material.occlusionStrength)}, 1), 1));
    }

    if (material.normalTexture) {
        if (const std::optional<std::size_t> graph = graphics3d::GltfTexturePrograms3D::findGraph(*material.normalTexture)) {
            result.painted.push_back({.slot = "normal", .graph = programs.describe(*graph), .reason = "a shader reads the slopes of a normal map from the texels of a texture"});
        }

        inputs.emplace("normal", ShaderGraphBuilder::writeInput(builder.readNormal(addTexture(source.value("normalTexture", core::Json()), false), material.normalScale), 3));
    }

    const float strength = material.emissiveStrength.value_or(1.0F);
    const math::Vec3 light = material.emissiveFactor * strength;
    if (light != math::Vec3{}) {
        Value emission = ShaderGraphBuilder::constant({light.x, light.y, light.z, 0.0F}, 3);
        if (material.emissiveTexture) {
            emission = scale(readSlot(material.emissiveTexture, source.value("emissiveTexture", core::Json()), true, "emissive"), emission, 3);
        }

        inputs.emplace("emission", ShaderGraphBuilder::writeInput(emission, 3));
    }

    if (material.ior) {
        inputs.emplace("ior", *material.ior);
    }

    static_cast<void>(builder.getGraph().addNode("surface", {.inputs = std::move(inputs)}));
}

MaterialShaderWriter::Value MaterialShaderWriter::readSlot(const std::optional<gltf::GltfMaterial3D::TextureInfo>& info, core::Json link, bool isColor, std::string_view slot) {
    if (std::optional<Value> value = writeGraph(*info, slot)) {
        return std::move(*value);
    }

    const std::string name = addTexture(std::move(link), isColor);
    return made.builder.readTexture(name, made.builder.placeTexture(name));
}

// The value of a graph shows as the texture that the engine would paint: held between 0 and 1, one number as gray, two as red and green, and only a fourth one as an alpha.
std::optional<MaterialShaderWriter::Value> MaterialShaderWriter::writeGraph(const gltf::GltfMaterial3D::TextureInfo& info, std::string_view slot) {
    const std::optional<std::size_t> graph = graphics3d::GltfTexturePrograms3D::findGraph(info);
    if (!graph) {
        return std::nullopt;
    }

    Draft trial = made;
    ShaderGraphBuilder& builder = trial.builder;
    try {
        const graphics3d::GltfTexturePrograms3D::Program& program = programs.compile(programs.readOutput(info));
        if (program.getCoordinates().value_or(0) != 0) {
            throw std::invalid_argument(std::format("it reads the set {} of texture coordinates, while a material graph reads the first alone.", *program.getCoordinates()));
        }

        // clang-format off
        ProceduralGraphWriter writer(builder, program, [this, &trial](std::size_t texture, const Sampling& sampling, bool hasLevels) {
            return addImage(trial, texture, sampling, hasLevels);
        });
        // clang-format on
        const Value value = writer.write();
        const Value held = builder.call("hold", {value}, value.lanes);
        const Value zero = ShaderGraphBuilder::constant(0.0F);
        const Value one = ShaderGraphBuilder::constant(1.0F);
        Value shown = held;
        switch (value.lanes) {
        case 1:
            shown = builder.join({held, held, held, one});
            break;
        case 2:
            shown = builder.join({held, zero, one});
            break;
        case 3:
            shown = builder.join({held, one});
            break;
        default:
            break;
        }

        made = std::move(trial);
        result.isCompiled = true;
        return shown;
    } catch (const std::invalid_argument& failure) {
        result.painted.push_back({.slot = std::string(slot), .graph = programs.describe(*graph), .reason = readReason(failure)});
        return std::nullopt;
    }
}

// The keys that a slot adds to the link of its texture say nothing of the texture, so the slots that share one share its parameter too.
std::string MaterialShaderWriter::addTexture(core::Json link, bool isColor) {
    for (const char* key : {"scale", "strength", "extras"}) {
        link.erase(key);
    }

    const std::optional<std::string> name = made.builder.addTexture(link, isColor);
    if (!name) {
        throw std::invalid_argument(std::format("it reads more than the {} textures that a material graph takes", ShaderGraphBuilder::kMaxTextures));
    }

    return *name;
}

std::string MaterialShaderWriter::addImage(Draft& draft, std::size_t texture, const Sampling& sampling, bool hasLevels) const {
    if (texture >= document.textures.size() || !document.textures[texture].getImage()) {
        throw std::invalid_argument(std::format("it reads the texture {}, which has no image that Haylen reads.", texture));
    }

    // The numbers of a sampler are those of the format: 9728 for the nearest texel, 9729 for the linear filter and 9987 for the linear filter between the mipmaps too.
    const bool isNearest = sampling.filter == procedural3d::TexturePicture3D::Filter::Closest;
    const int shrink = isNearest ? 9728 : (hasLevels ? 9987 : 9729);
    const core::Json held = json.value("samplers", core::Json::array());
    core::Json copy = json["textures"][texture];
    copy["sampler"] = place(held, draft.samplers, {{"magFilter", isNearest ? 9728 : 9729}, {"minFilter", shrink}, {"wrapS", getWrap(sampling.edgeU)}, {"wrapT", getWrap(sampling.edgeV)}});
    if (copy.contains("extensions")) {
        copy["extensions"].erase("KHR_texture_video");
    }

    const std::optional<std::string> name = draft.builder.addTexture({{"index", place(json["textures"], draft.textures, std::move(copy))}}, sampling.isColor);
    if (!name) {
        throw std::invalid_argument(std::format("it reads more than the {} textures that a material graph takes.", ShaderGraphBuilder::kMaxTextures));
    }

    return *name;
}

int MaterialShaderWriter::getWrap(procedural3d::TexturePicture3D::Edge edge) noexcept {
    switch (edge) {
    case procedural3d::TexturePicture3D::Edge::Constant:
    case procedural3d::TexturePicture3D::Edge::Clamp:
        return 33071;
    case procedural3d::TexturePicture3D::Edge::Mirror:
        return 33648;
    case procedural3d::TexturePicture3D::Edge::Periodic:
        break;
    }

    return 10497;
}

std::size_t MaterialShaderWriter::place(const core::Json& held, core::Json& added, core::Json item) {
    if (const auto found = std::ranges::find(held, item); found != held.end()) {
        return static_cast<std::size_t>(found - held.begin());
    }

    if (const auto found = std::ranges::find(added, item); found != added.end()) {
        return held.size() + static_cast<std::size_t>(found - added.begin());
    }

    added.push_back(std::move(item));
    return held.size() + added.size() - 1;
}

} // namespace haylen::tools::model
