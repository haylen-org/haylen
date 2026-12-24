#include "3d/graphics/ModelExporter3D.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "3d/graphics/ModelClips3D.hpp"
#include "3d/graphics/ModelMaterials3D.hpp"
#include "3d/graphics/ModelMeshes3D.hpp"
#include "3d/graphics/ModelRoot3D.hpp"
#include "3d/graphics/ModelScene3D.hpp"
#include "3d/graphics/RgbdLight3D.hpp"
#include "haylen/3d/animation/Skin3D.hpp"
#include "haylen/3d/gltf/Accessor.hpp"
#include "haylen/3d/gltf/Buffer.hpp"
#include "haylen/3d/gltf/Image.hpp"
#include "haylen/3d/gltf/Node.hpp"
#include "haylen/3d/gltf/Writer.hpp"
#include "haylen/3d/lighting/LightHarmonics3D.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/graphics/TextureWriter.hpp"
#include "haylen/math/ColorSpace.hpp"
#include "haylen/math/Transform3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

struct ModelExporter3D::Work {
    graphics::Device& device;
    core::JobSystem& jobs;
    ModelExport3D options{};
    ModelExport3D::Callback done;
    core::Lifetime owner{};
    ModelPlan3D plan{};
    std::vector<std::vector<std::uint8_t>> images{};

    // The reflection probe whose faces the export reads, by its place in the plan, with the light of the faces it has.
    std::size_t reflection = 0;
    std::vector<graphics::Device::TargetLight> faces{};

    // The encoder of an export with Draco, or null.
    const gltf::DracoEncoder* draco = nullptr;
};

void ModelExporter3D::encode(const Source& source, std::span<const nodes3d::Node3D> nodes, const ModelExport3D& options, ModelExport3D::Callback done, core::Lifetime owner) {
    options.check();
    const bool compresses = options.compress == ModelExport3D::Compression::Draco;
    if (compresses && source.draco == nullptr) {
        throw std::invalid_argument("The value \"draco\" of the option \"compress\" needs the plugin \"haylen.gltf.draco\", which is off by default. Add it to \"engine.add\" in \"haylen.json\" to use it.");
    }

    const auto work = std::make_shared<Work>(Work{.device = source.device, .jobs = source.jobs, .options = options, .done = std::move(done), .owner = std::move(owner), .draco = compresses ? source.draco : nullptr});
    ModelPlan3D& plan = work->plan;
    plan.document.asset.version = "2.0";
    plan.document.asset.generator = "Haylen";
    ModelMaterials3D materials(plan, options.images);
    ModelScene3D scene(plan, materials, source.types, source.aspect);
    scene.add(nodes);
    if (options.animations) {
        ModelClips3D(plan, scene, materials, source.copies, source.aspect).add();
    }

    if (std::ranges::any_of(scene.getPlaced(), [&source](const ModelScene3D::Placed& placed) { return source.voices.getSounds(ModelRoot3D::of(placed.node)) != nullptr; })) {
        plan.warnings.insert("The export of a model leaves out the sounds of its copies.");
    }

    logWarnings(plan);
    readImage(work);
}

void ModelExporter3D::logWarnings(ModelPlan3D& plan) {
    for (const std::string& warning : plan.warnings) {
        core::Log::warning("{}", warning);
    }

    plan.warnings.clear();
}

void ModelExporter3D::readImage(const std::shared_ptr<Work>& work) {
    const std::size_t place = work->images.size();
    if (place == work->plan.images.size()) {
        readFace(work);
        return;
    }

    const ModelPlan3D::Image& image = work->plan.images[place];
    // clang-format off
    const auto fail = [work](const std::string& error) {
        work->done(std::nullopt, error);
    };
    if (work->plan.document.images[place].mimeType == "image/ktx2") {
        graphics::TextureWriter::encode(work->device, work->jobs, image.texture, graphics::TextureWriter::Format::Ktx2, {}, [work, fail](core::Result<std::vector<std::uint8_t>> file) {
            if (!file.isOk()) {
                fail(file.getFailure().message);
                return;
            }

            keepImage(work, std::move(file).getValue());
        }, work->owner);
        return;
    }

    work->device.readTexture(image.texture, {.mipLevel = 0, .layer = image.layer}, [work, fail](core::Result<graphics::Image> pixels) {
        if (!pixels.isOk()) {
            fail(pixels.getFailure().message);
            return;
        }

        encodeImage(work, std::move(pixels).getValue());
    }, work->owner);
    // clang-format on
}

void ModelExporter3D::encodeImage(const std::shared_ptr<Work>& work, graphics::Image image) {
    const ModelPlan3D::Image& source = work->plan.images[work->images.size()];
    ModelExport3D made = work->options;
    if (source.keepsValues) {
        made.images = ModelExport3D::Images::Png;
    }

    // clang-format off
    work->jobs.run([pixels = std::move(image), encodes = source.encodes, options = made]() mutable {
        return encodePixels(std::move(pixels), encodes, options);
    }, [work](core::JobSystem::Result<std::vector<std::uint8_t>> result) {
        if (!result.isOk()) {
            work->done(std::nullopt, result.error);
            return;
        }

        keepImage(work, std::move(*result.value));
    }, {.owner = work->owner});
    // clang-format on
}

void ModelExporter3D::keepImage(const std::shared_ptr<Work>& work, std::vector<std::uint8_t> file) {
    work->images.push_back(std::move(file));
    readImage(work);
}

void ModelExporter3D::readFace(const std::shared_ptr<Work>& work) {
    if (work->reflection == work->plan.reflections.size()) {
        finish(work);
        return;
    }

    const std::array<graphics::Texture, 6>& faces = work->plan.reflections[work->reflection].faces;
    if (work->faces.size() == faces.size()) {
        encodeFaces(work);
        return;
    }

    // clang-format off
    work->device.readTextureLight(faces[work->faces.size()], {.mipLevel = 0, .layer = 0}, [work](core::Result<graphics::Device::TargetLight> light) {
        if (!light.isOk()) {
            work->done(std::nullopt, light.getFailure().message);
            return;
        }

        work->faces.push_back(std::move(light).getValue());
        readFace(work);
    }, work->owner);
    // clang-format on
}

void ModelExporter3D::encodeFaces(const std::shared_ptr<Work>& work) {
    std::array<bool, 6> encoded{};
    std::ranges::transform(work->plan.reflections[work->reflection].faces, encoded.begin(), [](const graphics::Texture& face) { return face.getColorSpace() == graphics::Texture::ColorSpace::Srgb; });

    // clang-format off
    work->jobs.run([faces = std::exchange(work->faces, {}), encoded] {
        return encodeLight(faces, encoded);
    }, [work](core::JobSystem::Result<Faces> result) {
        if (!result.isOk()) {
            work->done(std::nullopt, result.error);
            return;
        }

        keepFaces(work, std::move(*result.value));
    }, {.owner = work->owner});
    // clang-format on
}

void ModelExporter3D::keepFaces(const std::shared_ptr<Work>& work, Faces faces) {
    gltf::Document& document = work->plan.document;
    std::array<std::size_t, 6> images{};
    for (std::size_t face = 0; face < images.size(); ++face) {
        images[face] = document.images.size();
        document.images.emplace_back().mimeType = "image/png";
        work->images.push_back(std::move(faces.files[face]));
    }

    for (const std::size_t node : work->plan.reflections[work->reflection].nodes) {
        gltf::Node::ReflectionProbe& probe = *document.nodes[node].reflectionProbe;
        probe.faces = images;
        probe.intensity *= faces.scale;
    }

    ++work->reflection;
    readFace(work);
}

void ModelExporter3D::finish(const std::shared_ptr<Work>& work) {
    // clang-format off
    work->jobs.run([work] {
        return write(work->plan, work->images, work->options, work->draco);
    }, [work](core::JobSystem::Result<std::vector<std::uint8_t>> result) {
        logWarnings(work->plan);
        work->done(std::move(result.value), result.error);
    }, {.owner = work->owner});
    // clang-format on
}

// A JPEG file has no alpha, so an image with alpha stays a PNG file.
std::vector<std::uint8_t> ModelExporter3D::encodePixels(graphics::Image image, bool encodes, const ModelExport3D& options) {
    if (encodes) {
        std::vector<std::uint8_t> pixels(image.getPixels().begin(), image.getPixels().end());
        for (std::size_t byte = 0; byte < pixels.size(); ++byte) {
            if (byte % 4 != 3) {
                pixels[byte] = static_cast<std::uint8_t>(math::ColorSpace::encodeSrgb(static_cast<float>(pixels[byte]) / 255.0F) * 255.0F + 0.5F);
            }
        }

        image = graphics::Image(image.getWidth(), image.getHeight(), std::move(pixels));
    }

    const std::span<const std::uint8_t> pixels = image.getPixels();
    bool opaque = true;
    for (std::size_t alpha = 3; opaque && alpha < pixels.size(); alpha += 4) {
        opaque = pixels[alpha] == 255;
    }

    if (options.images == ModelExport3D::Images::Jpeg && opaque) {
        return image.encodeJpeg(options.quality.value_or(graphics::Image::kDefaultJpegQuality));
    }

    return image.encodePng();
}

// Light that the images hold whole takes the scale of its brightest pixel, so the faces that a bake wrote keep the scale of their file however often the file is written again. Only stronger light may be cut, as a bake cuts it.
ModelExporter3D::Faces ModelExporter3D::encodeLight(const std::vector<graphics::Device::TargetLight>& faces, const std::array<bool, 6>& encoded) {
    // The largest half float stands for light that a texture holds as infinite, and black for what is no number.
    constexpr float kStrongest = 65504.0F;
    std::vector<std::vector<math::Vec3>> light(faces.size());
    for (std::size_t face = 0; face < faces.size(); ++face) {
        const std::vector<float>& values = faces[face].values;
        light[face].reserve(values.size() / 4);
        for (std::size_t pixel = 0; pixel < values.size(); pixel += 4) {
            std::array<float, 3> color{};
            for (std::size_t channel = 0; channel < color.size(); ++channel) {
                const float value = values[pixel + channel];
                color[channel] = std::min(std::max(0.0F, encoded[face] ? math::ColorSpace::decodeSrgb(value) : value), kStrongest);
            }

            light[face].push_back({color[0], color[1], color[2]});
        }
    }

    const std::vector<RgbdLight3D::Pixels> pixels(light.begin(), light.end());
    const RgbdLight3D::Range range = RgbdLight3D::measure(pixels);
    const bool whole = range.brightest > 0.0F && range.brightest <= RgbdLight3D::kBrightest;
    Faces made{.scale = whole ? range.brightest / RgbdLight3D::kBrightest : range.getScale()};
    for (std::size_t face = 0; face < faces.size(); ++face) {
        made.files.push_back(RgbdLight3D::encode(faces[face].width, faces[face].height, pixels[face], made.scale).encodePng());
    }

    return made;
}

std::vector<std::uint8_t> ModelExporter3D::write(ModelPlan3D& plan, const std::vector<std::vector<std::uint8_t>>& images, const ModelExport3D& options, const gltf::DracoEncoder* draco) {
    ModelAccessors3D accessors(plan.document, options, draco);
    for (std::size_t mesh = 0; mesh < plan.meshes.size(); ++mesh) {
        ModelMeshes3D::write(plan, mesh, accessors);
    }

    for (std::size_t skin = 0; skin < plan.skins.size(); ++skin) {
        writeSkin(plan, skin, accessors);
    }

    for (const ModelPlan3D::Copies& copies : plan.copies) {
        writeCopies(plan, copies, accessors);
    }

    for (const ModelPlan3D::LightProbes& source : plan.lightProbes) {
        writeLightProbes(plan, source, accessors);
    }

    for (const ModelPlan3D::Clip& clip : plan.clips) {
        ModelClips3D::write(plan, clip, accessors);
    }

    // A file starts with the signature of its format, and those of JPEG files start with this byte.
    constexpr std::uint8_t kJpegStart = 0xFF;
    for (std::size_t place = 0; place < images.size(); ++place) {
        gltf::Image& image = plan.document.images[place];
        if (images[place].front() == kJpegStart) {
            image.mimeType = "image/jpeg";
        }

        image.storage = gltf::Buffer::Storage::BufferView;
        image.bufferView = accessors.addBytes(std::as_bytes(std::span(images[place])));
    }

    return gltf::Writer::write(plan.document);
}

void ModelExporter3D::writeSkin(ModelPlan3D& plan, std::size_t skin, ModelAccessors3D& accessors) {
    const std::span<const animation3d::Skin3D::Joint> joints = plan.skins[skin]->getJoints();
    std::vector<float> matrices;
    matrices.reserve(joints.size() * 16);
    for (const animation3d::Skin3D::Joint& joint : joints) {
        matrices.insert(matrices.end(), joint.inverseBindMatrix.values.begin(), joint.inverseBindMatrix.values.end());

        // The last row of an affine matrix holds these numbers exactly in glTF.
        const std::size_t last = matrices.size() - 16;
        matrices[last + 3] = 0.0F;
        matrices[last + 7] = 0.0F;
        matrices[last + 11] = 0.0F;
        matrices[last + 15] = 1.0F;
    }

    plan.document.skins[skin].inverseBindMatrices = accessors.addFloats(matrices, gltf::Accessor::Type::Mat4, ModelAccessors3D::Use::Values);
}

// The attributes besides the transform keep names of the app, which start with an underscore, and stand in the order of their names.
void ModelExporter3D::writeCopies(ModelPlan3D& plan, const ModelPlan3D::Copies& copies, ModelAccessors3D& accessors) {
    using Type = gltf::Accessor::Type;
    const Copies3D& source = copies.copies;
    const std::size_t attributes = source.getAttributeCount();
    std::vector<float> translations;
    std::vector<float> rotations;
    std::vector<float> scales;
    std::vector<float> tints;
    std::vector<float> data;
    std::vector<float> places;
    std::vector<std::vector<float>> values(attributes);
    for (std::size_t copy = 0; copy < source.transforms.size(); ++copy) {
        if (!source.isVisible(copy)) {
            continue;
        }

        const math::Transform3D transform = ModelScene3D::split(source.transforms[copy]);
        translations.insert(translations.end(), {transform.position.x, transform.position.y, transform.position.z});
        rotations.insert(rotations.end(), {transform.rotation.x, transform.rotation.y, transform.rotation.z, transform.rotation.w});
        scales.insert(scales.end(), {transform.scale.x, transform.scale.y, transform.scale.z});
        if (!source.tints.empty()) {
            const math::Color tint = source.tints[copy].getLinear();
            tints.insert(tints.end(), {tint.r, tint.g, tint.b, tint.a});
        }

        if (!source.customData.empty()) {
            const math::Vec4& custom = source.customData[copy];
            data.insert(data.end(), {custom.x, custom.y, custom.z, custom.w});
        }

        if (!source.lightMapPlaces.empty()) {
            const math::Vec4& place = source.lightMapPlaces[copy];
            places.insert(places.end(), {place.x, place.y, place.z, place.w});
        }

        for (std::size_t attribute = 0; attribute < attributes; ++attribute) {
            const math::Vec4& value = source.attributes[copy * attributes + attribute];
            values[attribute].insert(values[attribute].end(), {value.x, value.y, value.z, value.w});
        }
    }

    std::vector<gltf::Mesh::Attribute>& made = plan.document.nodes[copies.node].instanceAttributes;
    // clang-format off
    const auto add = [&made, &accessors](std::string name, const std::vector<float>& floats, Type type) {
        if (!floats.empty()) {
            made.push_back({.name = std::move(name), .accessor = accessors.addFloats(floats, type, ModelAccessors3D::Use::Values)});
        }
    };
    // clang-format on
    add("ROTATION", rotations, Type::Vec4);
    add("SCALE", scales, Type::Vec3);
    add("TRANSLATION", translations, Type::Vec3);
    for (std::size_t attribute = 0; attribute < attributes; ++attribute) {
        add(std::format("_ATTRIBUTE_{}", attribute), values[attribute], Type::Vec4);
    }

    add("_COLOR_0", tints, Type::Vec4);
    add("_CUSTOM_DATA", data, Type::Vec4);
    add(std::string(gltf::Node::kLightMapPlaces), places, Type::Vec4);
}

// The light of the file takes the intensity of the grid, which the file does not hold.
void ModelExporter3D::writeLightProbes(ModelPlan3D& plan, const ModelPlan3D::LightProbes& source, ModelAccessors3D& accessors) {
    std::vector<float> light;
    light.reserve(source.probes.getHarmonics().size() * lighting3d::LightHarmonics3D::kCount * 3);
    for (const lighting3d::LightHarmonics3D& harmonics : source.probes.getHarmonics()) {
        for (const math::Vec3& color : harmonics.colors) {
            const math::Vec3 scaled = color * source.intensity;
            light.insert(light.end(), {scaled.x, scaled.y, scaled.z});
        }
    }

    gltf::Node::LightProbes& made = *plan.document.nodes[source.node].lightProbes;
    made.harmonics = accessors.addFloats(light, gltf::Accessor::Type::Vec3, ModelAccessors3D::Use::Values);
    if (!source.probes.getWeights().empty()) {
        made.weights = accessors.addFloats(source.probes.getWeights(), gltf::Accessor::Type::Scalar, ModelAccessors3D::Use::Values);
    }
}

} // namespace haylen::graphics3d
