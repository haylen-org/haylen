#include "3d/gltf/MaterialWriter.hpp"

#include <cmath>
#include <utility>

#include "3d/gltf/FormatNames.hpp"

namespace haylen::gltf {

MaterialWriter::MaterialWriter(const Material& source, ObjectWriter& objectWriter) : material(source), objects(objectWriter), extensions(ObjectWriter::copyExtensions(source.extensions)) {}

core::Json MaterialWriter::write(const Material& material, ObjectWriter& objects) {
    MaterialWriter writer(material, objects);
    core::Json object = writer.writeCore();
    writer.writeSurfaceLayers();
    writer.writeValues();
    writer.writeTransmissionLayers();
    writer.writeImpostor();
    writer.writeLightMap();

    // The shader is a file of the build beside the document, which a document written elsewhere would miss, while the slots of the material hold the graphs that it came from.
    static_cast<void>(ObjectWriter::open(writer.extensions, FormatNames::kMaterialShader, false));
    if (core::Json* lod = ObjectWriter::open(writer.extensions, FormatNames::kLod, !material.lods.empty())) {
        (*lod)["ids"] = material.lods;
    }

    objects.finish(object, std::move(writer.extensions), material.extras);
    return object;
}

core::Json MaterialWriter::writeCore() {
    core::Json surface = core::Json::object();
    ObjectWriter::set(surface, "baseColorFactor", ObjectWriter::numbers(material.baseColorFactor), {1.0, 1.0, 1.0, 1.0});
    ObjectWriter::set(surface, "metallicFactor", ObjectWriter::number(material.metallicFactor), 1.0);
    ObjectWriter::set(surface, "roughnessFactor", ObjectWriter::number(material.roughnessFactor), 1.0);
    setTexture(surface, "baseColorTexture", material.baseColorTexture);
    setTexture(surface, "metallicRoughnessTexture", material.metallicRoughnessTexture);
    objects.finish(surface, ObjectWriter::copyExtensions(material.pbrExtensions), material.pbrExtras);

    core::Json object = core::Json::object();
    ObjectWriter::setName(object, material.name);
    ObjectWriter::set(object, "pbrMetallicRoughness", std::move(surface), core::Json::object());
    setTexture(object, "normalTexture", material.normalTexture, "scale", material.normalScale);
    setTexture(object, "occlusionTexture", material.occlusionTexture, "strength", material.occlusionStrength);
    setTexture(object, "emissiveTexture", material.emissiveTexture);
    ObjectWriter::set(object, "emissiveFactor", ObjectWriter::numbers(material.emissiveFactor), {0.0, 0.0, 0.0});
    ObjectWriter::set(object, "alphaMode", FormatNames::AlphaModes::name(material.alphaMode), FormatNames::AlphaModes::name(Material::AlphaMode::Opaque));
    ObjectWriter::set(object, "alphaCutoff", ObjectWriter::number(material.alphaCutoff), 0.5);
    ObjectWriter::set(object, "doubleSided", material.doubleSided, false);
    return object;
}

// The layers that lie over the surface and change what it mirrors.
void MaterialWriter::writeSurfaceLayers() {
    if (core::Json* layer = ObjectWriter::open(extensions, "KHR_materials_clearcoat", material.clearcoat.has_value())) {
        ObjectWriter::set(*layer, "clearcoatFactor", ObjectWriter::number(material.clearcoat->factor), 0.0);
        ObjectWriter::set(*layer, "clearcoatRoughnessFactor", ObjectWriter::number(material.clearcoat->roughnessFactor), 0.0);
        setTexture(*layer, "clearcoatTexture", material.clearcoat->texture);
        setTexture(*layer, "clearcoatRoughnessTexture", material.clearcoat->roughnessTexture);
        setTexture(*layer, "clearcoatNormalTexture", material.clearcoat->normalTexture, "scale", material.clearcoat->normalScale);
    }

    if (core::Json* layer = ObjectWriter::open(extensions, "KHR_materials_specular", material.specular.has_value())) {
        ObjectWriter::set(*layer, "specularFactor", ObjectWriter::number(material.specular->factor), 1.0);
        ObjectWriter::set(*layer, "specularColorFactor", ObjectWriter::numbers(material.specular->colorFactor), {1.0, 1.0, 1.0});
        setTexture(*layer, "specularTexture", material.specular->texture);
        setTexture(*layer, "specularColorTexture", material.specular->colorTexture);
    }

    if (core::Json* layer = ObjectWriter::open(extensions, "KHR_materials_sheen", material.sheen.has_value())) {
        ObjectWriter::set(*layer, "sheenColorFactor", ObjectWriter::numbers(material.sheen->colorFactor), {0.0, 0.0, 0.0});
        ObjectWriter::set(*layer, "sheenRoughnessFactor", ObjectWriter::number(material.sheen->roughnessFactor), 0.0);
        setTexture(*layer, "sheenColorTexture", material.sheen->colorTexture);
        setTexture(*layer, "sheenRoughnessTexture", material.sheen->roughnessTexture);
    }

    if (core::Json* layer = ObjectWriter::open(extensions, "KHR_materials_iridescence", material.iridescence.has_value())) {
        ObjectWriter::set(*layer, "iridescenceFactor", ObjectWriter::number(material.iridescence->factor), 0.0);
        ObjectWriter::set(*layer, "iridescenceIor", ObjectWriter::number(material.iridescence->ior), 1.3);
        ObjectWriter::set(*layer, "iridescenceThicknessMinimum", ObjectWriter::number(material.iridescence->thicknessMinimum), 100.0);
        ObjectWriter::set(*layer, "iridescenceThicknessMaximum", ObjectWriter::number(material.iridescence->thicknessMaximum), 400.0);
        setTexture(*layer, "iridescenceTexture", material.iridescence->texture);
        setTexture(*layer, "iridescenceThicknessTexture", material.iridescence->thicknessTexture);
    }

    if (core::Json* layer = ObjectWriter::open(extensions, "KHR_materials_anisotropy", material.anisotropy.has_value())) {
        ObjectWriter::set(*layer, "anisotropyStrength", ObjectWriter::number(material.anisotropy->strength), 0.0);
        ObjectWriter::set(*layer, "anisotropyRotation", ObjectWriter::number(material.anisotropy->rotation), 0.0);
        setTexture(*layer, "anisotropyTexture", material.anisotropy->texture);
    }

    if (core::Json* layer = ObjectWriter::open(extensions, "KHR_materials_retroreflection", material.retroreflection.has_value())) {
        ObjectWriter::set(*layer, "retroreflectionFactor", ObjectWriter::number(material.retroreflection->factor), 0.0);
        setTexture(*layer, "retroreflectionTexture", material.retroreflection->texture);
    }
}

// The layers that let light into the surface and through it.
void MaterialWriter::writeTransmissionLayers() {
    if (core::Json* layer = ObjectWriter::open(extensions, "KHR_materials_transmission", material.transmission.has_value())) {
        ObjectWriter::set(*layer, "transmissionFactor", ObjectWriter::number(material.transmission->factor), 0.0);
        setTexture(*layer, "transmissionTexture", material.transmission->texture);
    }

    // A surface without an attenuation distance absorbs nothing, which JSON has no number for.
    if (core::Json* layer = ObjectWriter::open(extensions, "KHR_materials_volume", material.volume.has_value())) {
        const float distance = material.volume->attenuationDistance;
        ObjectWriter::set(*layer, "thicknessFactor", ObjectWriter::number(material.volume->thicknessFactor), 0.0);
        ObjectWriter::set(*layer, "attenuationDistance", std::isinf(distance) ? core::Json() : ObjectWriter::number(distance), core::Json());
        ObjectWriter::set(*layer, "attenuationColor", ObjectWriter::numbers(material.volume->attenuationColor), {1.0, 1.0, 1.0});
        setTexture(*layer, "thicknessTexture", material.volume->thicknessTexture);
    }

    if (core::Json* layer = ObjectWriter::open(extensions, "KHR_materials_diffuse_transmission", material.diffuseTransmission.has_value())) {
        ObjectWriter::set(*layer, "diffuseTransmissionFactor", ObjectWriter::number(material.diffuseTransmission->factor), 0.0);
        ObjectWriter::set(*layer, "diffuseTransmissionColorFactor", ObjectWriter::numbers(material.diffuseTransmission->colorFactor), {1.0, 1.0, 1.0});
        setTexture(*layer, "diffuseTransmissionTexture", material.diffuseTransmission->texture);
        setTexture(*layer, "diffuseTransmissionColorTexture", material.diffuseTransmission->colorTexture);
    }

    if (core::Json* layer = ObjectWriter::open(extensions, "KHR_materials_scatter", material.scatter.has_value())) {
        ObjectWriter::set(*layer, "scatterStrengthFactor", ObjectWriter::number(material.scatter->strengthFactor), 0.0);
        ObjectWriter::set(*layer, "multiscatterColorFactor", ObjectWriter::numbers(material.scatter->multiscatterColorFactor), {1.0, 1.0, 1.0});
        ObjectWriter::set(*layer, "scatterAnisotropy", ObjectWriter::number(material.scatter->anisotropy), 0.0);
        setTexture(*layer, "scatterStrengthTexture", material.scatter->strengthTexture);
        setTexture(*layer, "multiscatterColorTexture", material.scatter->multiscatterColorTexture);
    }
}

// The extensions that hold one number each, and the surface that no light reaches.
void MaterialWriter::writeValues() {
    if (core::Json* layer = ObjectWriter::open(extensions, "KHR_materials_dispersion", material.dispersion.has_value())) {
        ObjectWriter::set(*layer, "dispersion", ObjectWriter::number(*material.dispersion), 0.0);
    }

    if (core::Json* layer = ObjectWriter::open(extensions, "KHR_materials_emissive_strength", material.emissiveStrength.has_value())) {
        ObjectWriter::set(*layer, "emissiveStrength", ObjectWriter::number(*material.emissiveStrength), 1.0);
    }

    if (core::Json* layer = ObjectWriter::open(extensions, "KHR_materials_ior", material.ior.has_value())) {
        ObjectWriter::set(*layer, "ior", ObjectWriter::number(*material.ior), 1.5);
    }

    static_cast<void>(ObjectWriter::open(extensions, "KHR_materials_unlit", material.unlit));
}

void MaterialWriter::writeLightMap() {
    if (core::Json* layer = ObjectWriter::open(extensions, FormatNames::kLightmap, material.lightMap.has_value())) {
        setTexture(*layer, "lightMapTexture", material.lightMap->texture);
        (*layer)["range"] = ObjectWriter::number(material.lightMap->range);
        setTexture(*layer, "directionTexture", material.lightMap->directionTexture);
        setTexture(*layer, "shadowMaskTexture", material.lightMap->shadowMaskTexture);
        ObjectWriter::set(*layer, "bicubic", material.lightMap->bicubic, false);
    }
}

void MaterialWriter::writeImpostor() {
    if (core::Json* layer = ObjectWriter::open(extensions, "HAYLEN_impostor", material.impostor.has_value())) {
        const Material::Impostor& impostor = *material.impostor;
        (*layer)["views"] = impostor.views;
        ObjectWriter::set(*layer, "hemisphere", impostor.hemisphere, false);
        (*layer)["center"] = ObjectWriter::numbers(impostor.center);
        (*layer)["radius"] = ObjectWriter::number(impostor.radius);
        setTexture(*layer, "normalDepthTexture", impostor.normalDepthTexture);
    }
}

void MaterialWriter::setTexture(core::Json& object, std::string_view key, const std::optional<Material::TextureInfo>& texture) {
    object.erase(key);
    if (!texture) {
        return;
    }

    core::Json info{{"index", texture->index}};
    ObjectWriter::set(info, "texCoord", texture->texCoord, 0);
    core::Json held = ObjectWriter::copyExtensions(texture->extensions);
    if (core::Json* transform = ObjectWriter::open(held, "KHR_texture_transform", texture->transform.has_value())) {
        const Material::TextureTransform& placed = *texture->transform;
        ObjectWriter::set(*transform, "offset", ObjectWriter::numbers(placed.offset), {0.0, 0.0});
        ObjectWriter::set(*transform, "rotation", ObjectWriter::number(placed.rotation), 0.0);
        ObjectWriter::set(*transform, "scale", ObjectWriter::numbers(placed.scale), {1.0, 1.0});
        ObjectWriter::set(*transform, "texCoord", placed.texCoord ? core::Json(*placed.texCoord) : core::Json(), core::Json());
    }

    objects.finish(info, std::move(held), texture->extras);
    object[key] = std::move(info);
}

void MaterialWriter::setTexture(core::Json& object, std::string_view key, const std::optional<Material::TextureInfo>& texture, std::string_view factorKey, float factor) {
    setTexture(object, key, texture);
    if (texture) {
        ObjectWriter::set(object[key], factorKey, ObjectWriter::number(factor), 1.0);
    }
}

} // namespace haylen::gltf
