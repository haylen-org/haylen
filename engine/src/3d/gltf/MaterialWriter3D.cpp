#include "3d/gltf/MaterialWriter3D.hpp"

#include <cmath>
#include <utility>

#include "3d/gltf/FormatNames3D.hpp"

namespace haylen::gltf {

MaterialWriter3D::MaterialWriter3D(const GltfMaterial3D& source, ObjectWriter3D& objectWriter) : material(source), objects(objectWriter), extensions(ObjectWriter3D::copyExtensions(source.extensions)) {}

core::Json MaterialWriter3D::write(const GltfMaterial3D& material, ObjectWriter3D& objects) {
    MaterialWriter3D writer(material, objects);
    core::Json object = writer.writeCore();
    writer.writeSurfaceLayers();
    writer.writeValues();
    writer.writeTransmissionLayers();
    writer.writeImpostor();
    writer.writeLightMap();

    // The shader is a file of the build beside the document, which a document written elsewhere would miss, while the slots of the material hold the graphs that it came from.
    static_cast<void>(ObjectWriter3D::open(writer.extensions, FormatNames3D::kMaterialShader, false));
    if (core::Json* lod = ObjectWriter3D::open(writer.extensions, FormatNames3D::kLod, !material.lods.empty())) {
        (*lod)["ids"] = material.lods;
    }

    objects.finish(object, std::move(writer.extensions), material.extras);
    return object;
}

core::Json MaterialWriter3D::writeCore() {
    core::Json surface = core::Json::object();
    ObjectWriter3D::set(surface, "baseColorFactor", ObjectWriter3D::numbers(material.baseColorFactor), {1.0, 1.0, 1.0, 1.0});
    ObjectWriter3D::set(surface, "metallicFactor", ObjectWriter3D::number(material.metallicFactor), 1.0);
    ObjectWriter3D::set(surface, "roughnessFactor", ObjectWriter3D::number(material.roughnessFactor), 1.0);
    setTexture(surface, "baseColorTexture", material.baseColorTexture);
    setTexture(surface, "metallicRoughnessTexture", material.metallicRoughnessTexture);
    objects.finish(surface, ObjectWriter3D::copyExtensions(material.pbrExtensions), material.pbrExtras);

    core::Json object = core::Json::object();
    ObjectWriter3D::setName(object, material.name);
    ObjectWriter3D::set(object, "pbrMetallicRoughness", std::move(surface), core::Json::object());
    setTexture(object, "normalTexture", material.normalTexture, "scale", material.normalScale);
    setTexture(object, "occlusionTexture", material.occlusionTexture, "strength", material.occlusionStrength);
    setTexture(object, "emissiveTexture", material.emissiveTexture);
    ObjectWriter3D::set(object, "emissiveFactor", ObjectWriter3D::numbers(material.emissiveFactor), {0.0, 0.0, 0.0});
    ObjectWriter3D::set(object, "alphaMode", FormatNames3D::AlphaModes::name(material.alphaMode), FormatNames3D::AlphaModes::name(GltfMaterial3D::AlphaMode::Opaque));
    ObjectWriter3D::set(object, "alphaCutoff", ObjectWriter3D::number(material.alphaCutoff), 0.5);
    ObjectWriter3D::set(object, "doubleSided", material.doubleSided, false);
    return object;
}

// The layers that lie over the surface and change what it mirrors.
void MaterialWriter3D::writeSurfaceLayers() {
    if (core::Json* layer = ObjectWriter3D::open(extensions, "KHR_materials_clearcoat", material.clearcoat.has_value())) {
        ObjectWriter3D::set(*layer, "clearcoatFactor", ObjectWriter3D::number(material.clearcoat->factor), 0.0);
        ObjectWriter3D::set(*layer, "clearcoatRoughnessFactor", ObjectWriter3D::number(material.clearcoat->roughnessFactor), 0.0);
        setTexture(*layer, "clearcoatTexture", material.clearcoat->texture);
        setTexture(*layer, "clearcoatRoughnessTexture", material.clearcoat->roughnessTexture);
        setTexture(*layer, "clearcoatNormalTexture", material.clearcoat->normalTexture, "scale", material.clearcoat->normalScale);
    }

    if (core::Json* layer = ObjectWriter3D::open(extensions, "KHR_materials_specular", material.specular.has_value())) {
        ObjectWriter3D::set(*layer, "specularFactor", ObjectWriter3D::number(material.specular->factor), 1.0);
        ObjectWriter3D::set(*layer, "specularColorFactor", ObjectWriter3D::numbers(material.specular->colorFactor), {1.0, 1.0, 1.0});
        setTexture(*layer, "specularTexture", material.specular->texture);
        setTexture(*layer, "specularColorTexture", material.specular->colorTexture);
    }

    if (core::Json* layer = ObjectWriter3D::open(extensions, "KHR_materials_sheen", material.sheen.has_value())) {
        ObjectWriter3D::set(*layer, "sheenColorFactor", ObjectWriter3D::numbers(material.sheen->colorFactor), {0.0, 0.0, 0.0});
        ObjectWriter3D::set(*layer, "sheenRoughnessFactor", ObjectWriter3D::number(material.sheen->roughnessFactor), 0.0);
        setTexture(*layer, "sheenColorTexture", material.sheen->colorTexture);
        setTexture(*layer, "sheenRoughnessTexture", material.sheen->roughnessTexture);
    }

    if (core::Json* layer = ObjectWriter3D::open(extensions, "KHR_materials_iridescence", material.iridescence.has_value())) {
        ObjectWriter3D::set(*layer, "iridescenceFactor", ObjectWriter3D::number(material.iridescence->factor), 0.0);
        ObjectWriter3D::set(*layer, "iridescenceIor", ObjectWriter3D::number(material.iridescence->ior), 1.3);
        ObjectWriter3D::set(*layer, "iridescenceThicknessMinimum", ObjectWriter3D::number(material.iridescence->thicknessMinimum), 100.0);
        ObjectWriter3D::set(*layer, "iridescenceThicknessMaximum", ObjectWriter3D::number(material.iridescence->thicknessMaximum), 400.0);
        setTexture(*layer, "iridescenceTexture", material.iridescence->texture);
        setTexture(*layer, "iridescenceThicknessTexture", material.iridescence->thicknessTexture);
    }

    if (core::Json* layer = ObjectWriter3D::open(extensions, "KHR_materials_anisotropy", material.anisotropy.has_value())) {
        ObjectWriter3D::set(*layer, "anisotropyStrength", ObjectWriter3D::number(material.anisotropy->strength), 0.0);
        ObjectWriter3D::set(*layer, "anisotropyRotation", ObjectWriter3D::number(material.anisotropy->rotation), 0.0);
        setTexture(*layer, "anisotropyTexture", material.anisotropy->texture);
    }

    if (core::Json* layer = ObjectWriter3D::open(extensions, "KHR_materials_retroreflection", material.retroreflection.has_value())) {
        ObjectWriter3D::set(*layer, "retroreflectionFactor", ObjectWriter3D::number(material.retroreflection->factor), 0.0);
        setTexture(*layer, "retroreflectionTexture", material.retroreflection->texture);
    }
}

// The layers that let light into the surface and through it.
void MaterialWriter3D::writeTransmissionLayers() {
    if (core::Json* layer = ObjectWriter3D::open(extensions, "KHR_materials_transmission", material.transmission.has_value())) {
        ObjectWriter3D::set(*layer, "transmissionFactor", ObjectWriter3D::number(material.transmission->factor), 0.0);
        setTexture(*layer, "transmissionTexture", material.transmission->texture);
    }

    // A surface without an attenuation distance absorbs nothing, which JSON has no number for.
    if (core::Json* layer = ObjectWriter3D::open(extensions, "KHR_materials_volume", material.volume.has_value())) {
        const float distance = material.volume->attenuationDistance;
        ObjectWriter3D::set(*layer, "thicknessFactor", ObjectWriter3D::number(material.volume->thicknessFactor), 0.0);
        ObjectWriter3D::set(*layer, "attenuationDistance", std::isinf(distance) ? core::Json() : ObjectWriter3D::number(distance), core::Json());
        ObjectWriter3D::set(*layer, "attenuationColor", ObjectWriter3D::numbers(material.volume->attenuationColor), {1.0, 1.0, 1.0});
        setTexture(*layer, "thicknessTexture", material.volume->thicknessTexture);
    }

    if (core::Json* layer = ObjectWriter3D::open(extensions, "KHR_materials_diffuse_transmission", material.diffuseTransmission.has_value())) {
        ObjectWriter3D::set(*layer, "diffuseTransmissionFactor", ObjectWriter3D::number(material.diffuseTransmission->factor), 0.0);
        ObjectWriter3D::set(*layer, "diffuseTransmissionColorFactor", ObjectWriter3D::numbers(material.diffuseTransmission->colorFactor), {1.0, 1.0, 1.0});
        setTexture(*layer, "diffuseTransmissionTexture", material.diffuseTransmission->texture);
        setTexture(*layer, "diffuseTransmissionColorTexture", material.diffuseTransmission->colorTexture);
    }

    if (core::Json* layer = ObjectWriter3D::open(extensions, "KHR_materials_scatter", material.scatter.has_value())) {
        ObjectWriter3D::set(*layer, "scatterStrengthFactor", ObjectWriter3D::number(material.scatter->strengthFactor), 0.0);
        ObjectWriter3D::set(*layer, "multiscatterColorFactor", ObjectWriter3D::numbers(material.scatter->multiscatterColorFactor), {1.0, 1.0, 1.0});
        ObjectWriter3D::set(*layer, "scatterAnisotropy", ObjectWriter3D::number(material.scatter->anisotropy), 0.0);
        setTexture(*layer, "scatterStrengthTexture", material.scatter->strengthTexture);
        setTexture(*layer, "multiscatterColorTexture", material.scatter->multiscatterColorTexture);
    }
}

// The extensions that hold one number each, and the surface that no light reaches.
void MaterialWriter3D::writeValues() {
    if (core::Json* layer = ObjectWriter3D::open(extensions, "KHR_materials_dispersion", material.dispersion.has_value())) {
        ObjectWriter3D::set(*layer, "dispersion", ObjectWriter3D::number(*material.dispersion), 0.0);
    }

    if (core::Json* layer = ObjectWriter3D::open(extensions, "KHR_materials_emissive_strength", material.emissiveStrength.has_value())) {
        ObjectWriter3D::set(*layer, "emissiveStrength", ObjectWriter3D::number(*material.emissiveStrength), 1.0);
    }

    if (core::Json* layer = ObjectWriter3D::open(extensions, "KHR_materials_ior", material.ior.has_value())) {
        ObjectWriter3D::set(*layer, "ior", ObjectWriter3D::number(*material.ior), 1.5);
    }

    static_cast<void>(ObjectWriter3D::open(extensions, "KHR_materials_unlit", material.unlit));
}

void MaterialWriter3D::writeLightMap() {
    if (core::Json* layer = ObjectWriter3D::open(extensions, FormatNames3D::kLightmap, material.lightMap.has_value())) {
        setTexture(*layer, "lightMapTexture", material.lightMap->texture);
        (*layer)["range"] = ObjectWriter3D::number(material.lightMap->range);
        setTexture(*layer, "directionTexture", material.lightMap->directionTexture);
        setTexture(*layer, "shadowMaskTexture", material.lightMap->shadowMaskTexture);
        ObjectWriter3D::set(*layer, "bicubic", material.lightMap->bicubic, false);
    }
}

void MaterialWriter3D::writeImpostor() {
    if (core::Json* layer = ObjectWriter3D::open(extensions, "HAYLEN_impostor", material.impostor.has_value())) {
        const GltfMaterial3D::Impostor& impostor = *material.impostor;
        (*layer)["views"] = impostor.views;
        ObjectWriter3D::set(*layer, "hemisphere", impostor.hemisphere, false);
        (*layer)["center"] = ObjectWriter3D::numbers(impostor.center);
        (*layer)["radius"] = ObjectWriter3D::number(impostor.radius);
        setTexture(*layer, "normalDepthTexture", impostor.normalDepthTexture);
    }
}

void MaterialWriter3D::setTexture(core::Json& object, std::string_view key, const std::optional<GltfMaterial3D::TextureInfo>& texture) {
    object.erase(key);
    if (!texture) {
        return;
    }

    core::Json info{{"index", texture->index}};
    ObjectWriter3D::set(info, "texCoord", texture->texCoord, 0);
    core::Json held = ObjectWriter3D::copyExtensions(texture->extensions);
    if (core::Json* transform = ObjectWriter3D::open(held, "KHR_texture_transform", texture->transform.has_value())) {
        const GltfMaterial3D::TextureTransform& placed = *texture->transform;
        ObjectWriter3D::set(*transform, "offset", ObjectWriter3D::numbers(placed.offset), {0.0, 0.0});
        ObjectWriter3D::set(*transform, "rotation", ObjectWriter3D::number(placed.rotation), 0.0);
        ObjectWriter3D::set(*transform, "scale", ObjectWriter3D::numbers(placed.scale), {1.0, 1.0});
        ObjectWriter3D::set(*transform, "texCoord", placed.texCoord ? core::Json(*placed.texCoord) : core::Json(), core::Json());
    }

    objects.finish(info, std::move(held), texture->extras);
    object[key] = std::move(info);
}

void MaterialWriter3D::setTexture(core::Json& object, std::string_view key, const std::optional<GltfMaterial3D::TextureInfo>& texture, std::string_view factorKey, float factor) {
    setTexture(object, key, texture);
    if (texture) {
        ObjectWriter3D::set(object[key], factorKey, ObjectWriter3D::number(factor), 1.0);
    }
}

} // namespace haylen::gltf
