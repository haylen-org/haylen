#include "3d/graphics/MaterialFile3D.hpp"

#include <algorithm>
#include <cstddef>
#include <format>
#include <memory>
#include <stdexcept>

#include "haylen/3d/graphics/MapTexture3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureAssetOptions.hpp"

namespace haylen::graphics3d {

MaterialFile3D MaterialFile3D::read(std::span<const std::uint8_t> bytes, std::string_view path) {
    const std::string_view text(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    const core::Json document = core::JsonReader::parse(text, path);
    const core::JsonReader file(document, path);
    file.requireObject(kKeys);

    MaterialFile3D read;
    read.readPreset(file, path);
    read.readOptions(file);
    read.readFiles(file);
    read.readShaderValues(file);
    return read;
}

// The options of the file change those of its preset, and the preset brings its shader.
void MaterialFile3D::readPreset(const core::JsonReader& file, std::string_view path) {
    const std::optional<core::JsonReader> named = file.find("preset");
    if (!named) {
        return;
    }

    if (const std::optional<core::JsonReader> own = file.find("shader")) {
        own->failBecause("comes with a \"preset\", which brings the surface shader that it needs, so the file names one of the two.");
    }

    file.readInto("preset", preset.emplace());
    options = MaterialPresets3D::getOptions(*preset);
    for (const auto& item : file.getValue().items()) {
        try {
            MaterialPresets3D::checkOption(*preset, item.key(), "textures");
        } catch (const std::invalid_argument& error) {
            throw std::invalid_argument(describeFailure(path, error));
        }
    }
}

// The checks of the material, of its preset and of the uniforms of its shader name what is wrong, and the sentence before them names the file.
std::string MaterialFile3D::describeFailure(std::string_view path, const std::invalid_argument& error) {
    return std::format("The material file \"{}\" makes no material. {}", path, error.what());
}

// The options take the names and the values of the options of `graphics3d.newMaterial`, with colors as texts such as "#FF8800" and vectors as lists of numbers.
void MaterialFile3D::readOptions(const core::JsonReader& file) {
    file.readInto("softDistance", options.softDistance);
    file.readInto("model", options.model);
    file.readInto("baseColor", options.baseColor);
    file.readInto("metallic", options.metallic);
    file.readInto("roughness", options.roughness);
    file.readInto("normalScale", options.normalScale);
    file.readInto("occlusionStrength", options.occlusionStrength);
    file.readInto("emissiveColor", options.emissiveColor);
    file.readInto("emissiveStrength", options.emissiveStrength);
    file.readInto("projection", options.projection);
    file.readInto("projectionScale", options.projectionScale);
    file.readInto("projectionSharpness", options.projectionSharpness);
    file.readInto("stochasticTiling", options.stochasticTiling);
    file.readInto("imageLayout", options.imageLayout);
    file.readInto("toonBands", options.toonBands);
    file.readInto("toonSoftness", options.toonSoftness);
    file.readInto("hairShift", options.hairShift);
    file.readInto("rangeStart", options.rangeStart);
    file.readInto("rangeEnd", options.rangeEnd);
    file.readInto("environmentMapping", options.environmentMapping);
    file.readInto("environmentBlend", options.environmentBlend);
    file.readInto("environmentStrength", options.environmentStrength);
    file.readInto("alphaMode", options.alphaMode);
    file.readInto("alphaCutoff", options.alphaCutoff);
    file.readInto("depthWrite", options.depthWrite);
    file.readInto("fadeStart", options.fadeStart);
    file.readInto("fadeEnd", options.fadeEnd);
    file.readInto("transmission", options.transmission);
    file.readInto("ior", options.ior);
    file.readInto("refraction", options.refraction);
    file.readInto("thickness", options.thickness);
    file.readInto("attenuationColor", options.attenuationColor);
    file.readInto("attenuationDistance", options.attenuationDistance);
    file.readInto("dispersion", options.dispersion);
    file.readInto("caustics", options.caustics);
    file.readInto("specular", options.specular);
    file.readInto("specularColor", options.specularColor);
    file.readInto("clearcoat", options.clearcoat);
    file.readInto("clearcoatRoughness", options.clearcoatRoughness);
    file.readInto("clearcoatNormalScale", options.clearcoatNormalScale);
    file.readInto("sheenColor", options.sheenColor);
    file.readInto("sheenRoughness", options.sheenRoughness);
    file.readInto("iridescence", options.iridescence);
    file.readInto("iridescenceIor", options.iridescenceIor);
    file.readInto("iridescenceThicknessMinimum", options.iridescenceThicknessMinimum);
    file.readInto("iridescenceThicknessMaximum", options.iridescenceThicknessMaximum);
    file.readInto("anisotropy", options.anisotropy);
    file.readInto("anisotropyRotation", options.anisotropyRotation);
    file.readInto("diffuseTransmission", options.diffuseTransmission);
    file.readInto("diffuseTransmissionColor", options.diffuseTransmissionColor);
    file.readInto("transmissionScatter", options.transmissionScatter);
    file.readInto("transmissionScatterColor", options.transmissionScatterColor);
    file.readInto("transmissionScatterAnisotropy", options.transmissionScatterAnisotropy);
    file.readInto("flakes", options.flakes);
    file.readInto("flakeDensity", options.flakeDensity);
    file.readInto("flakeTilt", options.flakeTilt);
    file.readInto("flakeRoughness", options.flakeRoughness);
    file.readInto("flakeColor", options.flakeColor);
    file.readInto("retroreflection", options.retroreflection);
    file.readInto("subsurface", options.subsurface);
    file.readInto("subsurfaceColor", options.subsurfaceColor);
    file.readInto("subsurfaceRadius", options.subsurfaceRadius);
    file.readInto("subsurfaceRadiusScale", options.subsurfaceRadiusScale);
    file.readInto("subsurfaceAnisotropy", options.subsurfaceAnisotropy);
    file.readInto("heightScale", options.heightScale);
    file.readInto("detailNormalScale", options.detailNormalScale);
    file.readInto("normalSpace", options.normalSpace);
    file.readInto("bumpScale", options.bumpScale);
    file.readInto("displacementScale", options.displacementScale);
    file.readInto("displacementBias", options.displacementBias);
    file.readInto("lightMapRange", options.lightMapRange);
    file.readInto("lightMapMaxLod", options.lightMapMaxLod);
    file.readInto("lightMapBicubic", options.lightMapBicubic);
    file.readInto("doubleSided", options.doubleSided);
    file.readInto("singlePass", options.singlePass);
    file.readInto("shadowFaces", options.shadowFaces);
    file.readInto("clipMode", options.clipMode);
    file.readInto("clipShadows", options.clipShadows);
    std::optional<bool> closes;
    file.readInto("clipCap", closes);
    if (closes) {
        options.clipCap = Material3D::ClipCap{.closes = *closes};
    }

    file.readInto("overlay", options.overlay);
    file.readInto("toneMapped", options.toneMapped);
    file.readInto("fog", options.fog);
    file.readInto("blend", options.blend);
    file.readInto("depthTest", options.depthTest);
    file.readInto("depthBias", options.depthBias);
    file.readInto("depthBiasSlope", options.depthBiasSlope);
    file.readInto("renderOrder", options.renderOrder);
    file.readInto("shells", options.shells);
    file.readInto("contourWidth", options.contourWidth);
    file.readInto("contourUnit", options.contourUnit);
    file.readInto("contourColor", options.contourColor);
    file.readInto("wireframeWidth", options.wireframeWidth);
    file.readInto("wireframeColor", options.wireframeColor);
    file.readInto("wireframeOnly", options.wireframeOnly);
    file.readInto("flatShading", options.flatShading);
    file.readInto("dither", options.dither);
    file.readInto("reactive", options.reactive);

    readTransform(file, "baseColorTransform", options.baseColorTransform);
    readTransform(file, "metallicRoughnessTransform", options.metallicRoughnessTransform);
    readTransform(file, "normalTransform", options.normalTransform);
    readTransform(file, "occlusionTransform", options.occlusionTransform);
    readTransform(file, "emissiveTransform", options.emissiveTransform);

    readMap(file, "clearcoatMap", options.clearcoatMap);
    readMap(file, "clearcoatRoughnessMap", options.clearcoatRoughnessMap);
    readMap(file, "clearcoatNormalMap", options.clearcoatNormalMap);
    readMap(file, "sheenColorMap", options.sheenColorMap);
    readMap(file, "sheenRoughnessMap", options.sheenRoughnessMap);
    readMap(file, "specularMap", options.specularMap);
    readMap(file, "specularColorMap", options.specularColorMap);
    readMap(file, "iridescenceMap", options.iridescenceMap);
    readMap(file, "iridescenceThicknessMap", options.iridescenceThicknessMap);
    readMap(file, "anisotropyMap", options.anisotropyMap);
    readMap(file, "diffuseTransmissionMap", options.diffuseTransmissionMap);
    readMap(file, "diffuseTransmissionColorMap", options.diffuseTransmissionColorMap);
    readMap(file, "subsurfaceMap", options.subsurfaceMap);
    readMap(file, "subsurfaceColorMap", options.subsurfaceColorMap);
    readMap(file, "alphaMap", options.alphaMap);
    readMap(file, "heightMap", options.heightMap);
    readMap(file, "detailColorMap", options.detailColorMap);
    readMap(file, "detailNormalMap", options.detailNormalMap);
    readMap(file, "lightMap", options.lightMap);
    readMap(file, "lightMapDirection", options.lightMapDirection);
    readMap(file, "shadowMask", options.shadowMask);
    readMap(file, "transmissionMap", options.transmissionMap);
    readMap(file, "thicknessMap", options.thicknessMap);
    readMap(file, "retroreflectionMap", options.retroreflectionMap);
    readMap(file, "transmissionScatterMap", options.transmissionScatterMap);
    readMap(file, "transmissionScatterColorMap", options.transmissionScatterColorMap);
    readMap(file, "bumpMap", options.bumpMap);
    readMap(file, "displacementMap", options.displacementMap);
    readMap(file, "toonRampMap", options.toonRampMap);

    if (const std::optional<core::JsonReader> equation = file.find("blendEquation")) {
        options.blendEquation = readBlendEquation(*equation);
    }

    if (const std::optional<core::JsonReader> write = file.find("colorWrite")) {
        options.colorWrite = readColorWrite(*write);
    }

    if (const std::optional<core::JsonReader> stencil = file.find("stencil")) {
        options.stencil = readStencil(*stencil);
    }

    if (const std::optional<core::JsonReader> tags = file.find("tags")) {
        options.tags = readTags(*tags);
    }

    if (const std::optional<core::JsonReader> planes = file.find("clipPlanes")) {
        options.clipPlanes = readPlanes(*planes);
    }
}

// The textures of the material, the images of its map texture, one for each layer in order, and its shader are paths in the package.
void MaterialFile3D::readFiles(const core::JsonReader& file) {
    for (const TextureOption& texture : kTextures) {
        if (const std::optional<core::JsonReader> named = file.find(texture.key)) {
            textures.push_back(readTexture(*named, std::string(texture.key), texture.data));
        }
    }

    if (const std::optional<core::JsonReader> images = file.find("mapTexture")) {
        images->requireList();
        if (images->size() == 0) {
            images->fail("a list of the paths of one image or more, one for each layer of the map texture");
        }

        for (std::size_t index = 0; index < images->size(); ++index) {
            mapImages.push_back(images->item(index).readText());
        }
    }

    if (const std::optional<core::JsonReader> named = file.find("shader")) {
        shader = named->readText();
    }
}

// A value of the shader is a number, a list of numbers or a color text, and a texture of the shader is a path or an object with its path and the options of its load, as the textures of the material are.
void MaterialFile3D::readShaderValues(const core::JsonReader& file) {
    const std::optional<core::JsonReader> valueTable = file.find("values");
    const std::optional<core::JsonReader> textureTable = file.find("textures");
    const bool shaded = shader || (preset && !MaterialPresets3D::getSurface(*preset).empty());
    if ((valueTable || textureTable) && !shaded) {
        (valueTable ? *valueTable : *textureTable).failBecause("names values of a surface shader, so the material names its \"shader\" or a \"preset\" that has one.");
    }

    if (valueTable) {
        valueTable->requireObject();
        for (const auto& item : valueTable->getValue().items()) {
            const core::JsonReader reader = valueTable->at(item.key());
            Value value{.name = item.key()};
            if (item.value().is_string()) {
                value.color = reader.readColor();
            } else if (item.value().is_array()) {
                for (std::size_t index = 0; index < reader.size(); ++index) {
                    value.numbers.push_back(reader.item(index).readFloat());
                }
            } else {
                value.numbers.push_back(reader.readFloat());
            }

            values.push_back(std::move(value));
        }
    }

    if (textureTable) {
        textureTable->requireObject();
        for (const auto& item : textureTable->getValue().items()) {
            shaderTextures.push_back(readTexture(textureTable->at(item.key()), item.key(), false));
        }
    }
}

MaterialFile3D::TextureFile MaterialFile3D::readTexture(const core::JsonReader& reader, std::string target, bool data) {
    TextureFile texture{.target = std::move(target), .options = core::Json::object()};
    if (reader.getValue().is_string()) {
        texture.path = reader.readText();
    } else {
        reader.requireObject();
        texture.path = reader.at("path").readText();
        texture.options = reader.getValue();
        texture.options.erase("path");
        try {
            static_cast<void>(graphics::TextureAssetOptions::read(texture.options));
        } catch (const std::invalid_argument& error) {
            reader.failBecause(std::string("holds the options of a texture that no texture takes. ") + error.what());
        }
    }

    if (data && !texture.options.contains("colorSpace")) {
        texture.options["colorSpace"] = "linear";
    }

    return texture;
}

// A transform or a map that the file leaves out keeps the default of the material.
void MaterialFile3D::readTransform(const core::JsonReader& file, std::string_view key, Material3D::TextureTransform& transform) {
    const std::optional<core::JsonReader> reader = file.find(key);
    if (!reader) {
        return;
    }

    reader->requireObject(kTransformKeys);
    readTransformFields(*reader, transform);
}

void MaterialFile3D::readTransformFields(const core::JsonReader& reader, Material3D::TextureTransform& transform) {
    reader.readInto("texCoord", transform.texCoord);
    reader.readInto("offset", transform.offset);
    reader.readInto("rotation", transform.rotation);
    reader.readInto("scale", transform.scale);
}

// The layer of a map counts the layers of the map texture from 1, as it does in Lua.
void MaterialFile3D::readMap(const core::JsonReader& file, std::string_view key, Material3D::Map& map) {
    const std::optional<core::JsonReader> reader = file.find(key);
    if (!reader) {
        return;
    }

    reader->requireObject(kMapKeys);
    const core::JsonReader layer = reader->at("layer");
    const auto counted = layer.readWhole<int>();
    if (counted < 1) {
        layer.fail("a layer of the map texture counted from 1");
    }

    map = {.layer = counted - 1};
    readTransformFields(*reader, map.transform);
    reader->readInto("wrapU", map.wrapU);
    reader->readInto("wrapV", map.wrapV);
}

Material3D::BlendEquation MaterialFile3D::readBlendEquation(const core::JsonReader& reader) {
    reader.requireObject(kBlendKeys);
    Material3D::BlendEquation equation;
    reader.readInto("colorOperation", equation.colorOperation);
    reader.readInto("sourceColor", equation.sourceColor);
    reader.readInto("destinationColor", equation.destinationColor);
    reader.readInto("alphaOperation", equation.alphaOperation);
    reader.readInto("sourceAlpha", equation.sourceAlpha);
    reader.readInto("destinationAlpha", equation.destinationAlpha);
    return equation;
}

Material3D::ColorWrite MaterialFile3D::readColorWrite(const core::JsonReader& reader) {
    reader.requireObject(kWriteKeys);
    Material3D::ColorWrite write;
    reader.readInto("red", write.red);
    reader.readInto("green", write.green);
    reader.readInto("blue", write.blue);
    reader.readInto("alpha", write.alpha);
    return write;
}

// The fields of the front faces sit in the stencil itself, and those of the back faces, which draw as the front ones without them, in a table of their own.
Material3D::Stencil MaterialFile3D::readStencil(const core::JsonReader& reader) {
    reader.requireObject(kStencilKeys);
    Material3D::Stencil stencil{.front = readStencilFace(reader)};
    reader.readInto("reference", stencil.reference);
    reader.readInto("readMask", stencil.readMask);
    reader.readInto("writeMask", stencil.writeMask);
    if (const std::optional<core::JsonReader> back = reader.find("backFaces")) {
        back->requireObject(kStencilFaceKeys);
        stencil.back = readStencilFace(*back);
    }

    return stencil;
}

gpu::Device::StencilFace MaterialFile3D::readStencilFace(const core::JsonReader& reader) {
    gpu::Device::StencilFace face;
    reader.readInto("compare", face.compare);
    reader.readInto("fail", face.fail);
    reader.readInto("depthFail", face.depthFail);
    reader.readInto("pass", face.pass);
    return face;
}

std::vector<std::string> MaterialFile3D::readTags(const core::JsonReader& reader) {
    reader.requireList();
    std::vector<std::string> tags;
    tags.reserve(reader.size());
    for (std::size_t index = 0; index < reader.size(); ++index) {
        tags.push_back(reader.item(index).readText());
    }

    return tags;
}

std::vector<math::Plane3D> MaterialFile3D::readPlanes(const core::JsonReader& reader) {
    reader.requireList();
    std::vector<math::Plane3D> planes;
    planes.reserve(reader.size());
    for (std::size_t index = 0; index < reader.size(); ++index) {
        const core::JsonReader item = reader.item(index);
        item.requireObject(kPlaneKeys);
        const core::JsonReader facing = item.at("normal");
        const math::Vec3 normal = facing.read<math::Vec3>();
        if (normal.isZero()) {
            facing.fail("a direction, whose numbers are not all 0");
        }

        float distance = 0.0F;
        item.readInto("distance", distance);
        planes.push_back(math::Plane3D::fromNormal(normal, distance));
    }

    return planes;
}

std::vector<assets::Manager::Dependency> MaterialFile3D::getDependencies() const {
    std::vector<assets::Manager::Dependency> needed;
    for (const TextureFile& texture : textures) {
        needed.push_back({.type = "texture", .path = texture.path, .options = texture.options});
    }

    for (const TextureFile& texture : shaderTextures) {
        needed.push_back({.type = "texture", .path = texture.path, .options = texture.options});
    }

    for (const std::string& image : mapImages) {
        needed.push_back({.type = "image", .path = image, .options = core::Json::object()});
    }

    if (shader) {
        needed.push_back({.type = "shader", .path = *shader, .options = core::Json::object()});
    }

    return needed;
}

Material3D MaterialFile3D::create(assets::Manager& assets, graphics::Device& device, const Shaders3D& shaders, std::string_view path) const {
    Material3D::Options made = options;
    for (const TextureFile& texture : textures) {
        const auto found = std::ranges::find(kTextures, texture.target, &TextureOption::key);
        made.*(found->member) = assets.load<graphics::Texture>("texture", texture.path, texture.options);
    }

    std::vector<std::shared_ptr<graphics::Image>> images;
    std::vector<const graphics::Image*> layers;
    for (const std::string& image : mapImages) {
        images.push_back(assets.load<std::shared_ptr<graphics::Image>>("image", image));
        layers.push_back(images.back().get());
    }

    if (shader) {
        made.shader = assets.load<graphics::Shader>("shader", *shader);
    }

    try {
        if (const std::string_view surface = preset ? MaterialPresets3D::getSurface(*preset) : std::string_view(); !surface.empty()) {
            made.shader = shaders.getSurface(surface);
        }

        if (!layers.empty()) {
            made.mapTexture = MapTexture3D::create(device, layers);
        }

        Material3D material = Material3D::create(made);
        if (preset) {
            MaterialPresets3D::writeValues(*preset, material);
        }

        for (const Value& value : values) {
            if (value.color) {
                material.set(value.name, *value.color);
            } else {
                material.set(value.name, std::span<const float>(value.numbers));
            }
        }

        for (const TextureFile& texture : shaderTextures) {
            material.setTexture(texture.target, assets.load<graphics::Texture>("texture", texture.path, texture.options));
        }

        return material;
    } catch (const std::invalid_argument& error) {
        throw std::invalid_argument(describeFailure(path, error));
    }
}

} // namespace haylen::graphics3d
