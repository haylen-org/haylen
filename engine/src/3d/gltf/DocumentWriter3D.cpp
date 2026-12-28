#include "3d/gltf/DocumentWriter3D.hpp"

#include <algorithm>
#include <cmath>
#include <ranges>
#include <stdexcept>
#include <string>
#include <utility>

#include "3d/gltf/AudioGraphWriter3D.hpp"
#include "3d/gltf/BehaviorWriter3D.hpp"
#include "3d/gltf/FormatNames3D.hpp"
#include "3d/gltf/MaterialWriter3D.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::gltf {

DocumentWriter3D::DocumentWriter3D(const GltfDocument3D& source) : document(source), buffers(source) {}

core::Json DocumentWriter3D::write() {
    core::Json root{{"asset", writeAsset()}};
    setList(root, "nodes", document.nodes, [this](const GltfNode3D& node) { return writeNode(node); });
    setList(root, "meshes", document.meshes, [this](const GltfMesh3D& mesh) { return writeMesh(mesh); });
    setList(root, "materials", document.materials, [this](const GltfMaterial3D& material) { return MaterialWriter3D::write(material, objects); });
    setList(root, "textures", document.textures, [this](const GltfTexture3D& texture) { return writeTexture(texture); });
    setList(root, "samplers", document.samplers, [this](const GltfSampler3D& sampler) { return writeSampler(sampler); });
    setList(root, "cameras", document.cameras, [this](const GltfCamera3D& camera) { return writeCamera(camera); });
    setList(root, "skins", document.skins, [this](const GltfSkin3D& skin) { return writeSkin(skin); });
    setList(root, "scenes", document.scenes, [this](const GltfScene3D& scene) { return writeScene(scene); });
    setList(root, "accessors", document.accessors, [this](const GltfAccessor3D& accessor) { return writeAccessor(accessor); });
    ObjectWriter3D::setIndex(root, "scene", document.scene);

    core::Json animations = core::Json::array();
    for (const GltfAnimation3D& animation : document.animations) {
        if (!animation.channels.empty()) {
            animations.push_back(writeAnimation(animation));
        }
    }

    core::Json images = core::Json::array();
    for (std::size_t index = 0; index < document.images.size(); ++index) {
        images.push_back(writeImage(index));
    }

    ObjectWriter3D::set(root, "animations", std::move(animations), core::Json::array());
    ObjectWriter3D::set(root, "images", std::move(images), core::Json::array());
    objects.finish(root, writeDocumentExtensions(), document.extras);

    // The images, the videos, the sounds and the light profiles add buffer views, so the views and the buffers come after them, and the lists of extensions after every object.
    ObjectWriter3D::set(root, "bufferViews", buffers.writeViews(objects), core::Json::array());
    ObjectWriter3D::set(root, "buffers", buffers.writeBuffers(objects), core::Json::array());
    writeExtensionLists(root);
    return root;
}

core::Json DocumentWriter3D::writeAsset() {
    core::Json asset{{"version", document.asset.version.empty() ? "2.0" : document.asset.version}};
    ObjectWriter3D::set(asset, "minVersion", document.asset.minVersion, "");
    ObjectWriter3D::set(asset, "generator", document.asset.generator, "");
    ObjectWriter3D::set(asset, "copyright", document.asset.copyright, "");
    objects.finish(asset, ObjectWriter3D::copyExtensions(document.asset.extensions), document.asset.extras);
    return asset;
}

core::Json DocumentWriter3D::writeImage(std::size_t index) {
    const GltfImage3D& image = document.images[index];
    if (image.mimeType.empty()) {
        throw std::invalid_argument("The image " + std::to_string(index) + " of the model \"" + document.file + "\" is in a format that a glTF file cannot hold. Use a PNG, JPEG, WebP or KTX2 image.");
    }

    core::Json object{{"mimeType", image.mimeType}, {"bufferView", image.bufferView ? getView(*image.bufferView) : buffers.add(document.getImageBytes(index))}};
    ObjectWriter3D::setName(object, image.name);
    objects.finish(object, ObjectWriter3D::copyExtensions(image.extensions), image.extras);

    // A file that holds an image of a format that an extension brings lists the extension, whether a texture reads the image or not.
    if (const FormatNames3D::ImageSource* kind = FormatNames3D::findImageSource(image.mimeType)) {
        objects.addExtension(kind->extension);
    }

    return object;
}

core::Json DocumentWriter3D::writeSampler(const GltfSampler3D& sampler) {
    core::Json object = core::Json::object();
    ObjectWriter3D::setName(object, sampler.name);
    if (sampler.magFilter) {
        object["magFilter"] = FormatNames3D::getFilterCode(*sampler.magFilter);
    }

    if (sampler.minFilter) {
        object["minFilter"] = FormatNames3D::getFilterCode(*sampler.minFilter);
    }

    const std::uint64_t repeat = FormatNames3D::getWrapCode(GltfSampler3D::Wrap::Repeat);
    ObjectWriter3D::set(object, "wrapS", FormatNames3D::getWrapCode(sampler.wrapS), repeat);
    ObjectWriter3D::set(object, "wrapT", FormatNames3D::getWrapCode(sampler.wrapT), repeat);
    objects.finish(object, ObjectWriter3D::copyExtensions(sampler.extensions), sampler.extras);
    return object;
}

// The media type of each image decides which key of its texture names it, since the build of an app may encode any file beside a model into a KTX2 image. A key whose image still has its type keeps it, the image that the texture shows moves to the key of its type, and a fallback that no key takes any longer goes, so the texture shows the same image in the written file.
core::Json DocumentWriter3D::writeTexture(const GltfTexture3D& texture) {
    core::Json object = core::Json::object();
    core::Json extensions = ObjectWriter3D::copyExtensions(texture.extensions);
    ObjectWriter3D::setName(object, texture.name);
    ObjectWriter3D::setIndex(object, "sampler", texture.sampler);

    const std::optional<std::size_t> shown = texture.getImage();
    for (const std::optional<std::size_t> image : {shown, texture.source}) {
        if (image && !object.contains("source") && FormatNames3D::findImageSource(document.images.at(*image).mimeType) == nullptr) {
            object["source"] = *image;
        }
    }

    for (const FormatNames3D::ImageSource& kind : FormatNames3D::kImageSources) {
        const auto named = extensions.find(kind.extension);
        if (named != extensions.end() && document.images.at(named->at("source").get<std::size_t>()).mimeType == kind.mimeType) {
            continue;
        }

        extensions.erase(std::string(kind.extension));
        if (shown && document.images.at(*shown).mimeType == kind.mimeType) {
            extensions[kind.extension] = core::Json{{"source", *shown}};
        }
    }

    // A texture without a source has no fallback, so a reader needs the extension of the image that it shows.
    const FormatNames3D::ImageSource* needed = shown && !object.contains("source") ? FormatNames3D::findImageSource(document.images.at(*shown).mimeType) : nullptr;
    if (needed != nullptr) {
        required.emplace(needed->extension);
    }

    // A texture that shows a video alone has nothing to show in a reader without the extension.
    if (core::Json* video = ObjectWriter3D::open(extensions, FormatNames3D::kTextureVideo, texture.video.has_value())) {
        (*video)["source"] = texture.video->source;
        ObjectWriter3D::set(*video, "playhead", ObjectWriter3D::number(texture.video->playhead), 0.0);
        ObjectWriter3D::set(*video, "autoplay", texture.video->autoplay, false);
        ObjectWriter3D::set(*video, "loop", texture.video->loop, false);
        if (!shown) {
            required.emplace(FormatNames3D::kTextureVideo);
        }
    }

    objects.finish(object, std::move(extensions), texture.extras);
    return object;
}

// An accessor that Draco data fills names no buffer view, since the file holds its elements compressed alone.
core::Json DocumentWriter3D::writeAccessor(const GltfAccessor3D& accessor) {
    core::Json object{{"componentType", FormatNames3D::getComponentTypeCode(accessor.componentType)}, {"count", accessor.count}, {"type", FormatNames3D::AccessorTypes::name(accessor.type)}};
    ObjectWriter3D::setName(object, accessor.name);
    ObjectWriter3D::set(object, "normalized", accessor.normalized, false);
    const std::optional<std::size_t> view = accessor.bufferView ? buffers.findView(*accessor.bufferView) : std::nullopt;
    if (view) {
        object["bufferView"] = *view;
        ObjectWriter3D::set(object, "byteOffset", accessor.byteOffset, 0);
    } else if (accessor.bufferView) {
        required.emplace("KHR_draco_mesh_compression");
    }

    // clang-format off
    const auto writeBounds = [&accessor](const std::vector<double>& bounds) {
        core::Json list = core::Json::array();
        for (const double bound : bounds) {
            switch (accessor.componentType) {
            case GltfAccessor3D::ComponentType::Double:
                list.push_back(bound);
                break;
            case GltfAccessor3D::ComponentType::Float:
                list.push_back(ObjectWriter3D::number(static_cast<float>(bound)));
                break;
            default:
                list.push_back(static_cast<std::int64_t>(bound));
                break;
            }
        }

        return list;
    };
    // clang-format on
    ObjectWriter3D::set(object, "min", writeBounds(accessor.min), core::Json::array());
    ObjectWriter3D::set(object, "max", writeBounds(accessor.max), core::Json::array());
    if (accessor.sparse) {
        object["sparse"] = writeSparse(*accessor.sparse);
    }

    objects.finish(object, ObjectWriter3D::copyExtensions(accessor.extensions), accessor.extras);
    return object;
}

core::Json DocumentWriter3D::writeSparse(const GltfAccessor3D::Sparse& sparse) {
    core::Json indices{{"bufferView", getView(sparse.indicesBufferView)}, {"componentType", FormatNames3D::getComponentTypeCode(sparse.indicesComponentType)}};
    core::Json values{{"bufferView", getView(sparse.valuesBufferView)}};
    ObjectWriter3D::set(indices, "byteOffset", sparse.indicesByteOffset, 0);
    ObjectWriter3D::set(values, "byteOffset", sparse.valuesByteOffset, 0);
    core::Json object{{"count", sparse.count}, {"indices", std::move(indices)}, {"values", std::move(values)}};
    objects.finish(object, ObjectWriter3D::copyExtensions(sparse.extensions), sparse.extras);
    return object;
}

core::Json DocumentWriter3D::writePrimitive(const GltfMesh3D::Primitive& primitive) {
    core::Json object{{"attributes", writeAttributes(primitive.attributes)}};
    ObjectWriter3D::setIndex(object, "indices", primitive.indices);
    ObjectWriter3D::setIndex(object, "material", primitive.material);
    ObjectWriter3D::set(object, "mode", static_cast<int>(primitive.mode), static_cast<int>(GltfMesh3D::Primitive::Mode::Triangles));
    setList(object, "targets", primitive.targets, [](const std::vector<GltfMesh3D::Attribute>& target) { return writeAttributes(target); });

    core::Json extensions = ObjectWriter3D::copyExtensions(primitive.extensions);
    writeDraco(extensions, primitive);
    writeSplats(extensions, primitive);
    writePointOctree(extensions, primitive);
    if (core::Json* variants = ObjectWriter3D::open(extensions, FormatNames3D::kMaterialsVariants, !primitive.variantMaterials.empty())) {
        // clang-format off
        setList(*variants, "mappings", primitive.variantMaterials, [](const GltfMesh3D::Primitive::VariantMaterial& mapping) {
            core::Json item{{"material", mapping.material}, {"variants", mapping.variants}};
            ObjectWriter3D::setName(item, mapping.name);
            return item;
        });
        // clang-format on
    }

    objects.finish(object, std::move(extensions), primitive.extras);
    return object;
}

void DocumentWriter3D::writeDraco(core::Json& extensions, const GltfMesh3D::Primitive& primitive) const {
    core::Json* data = ObjectWriter3D::open(extensions, "KHR_draco_mesh_compression", primitive.draco.has_value());
    if (data == nullptr) {
        return;
    }

    core::Json attributes = core::Json::object();
    for (const GltfMesh3D::Primitive::Draco::Attribute& attribute : primitive.draco->attributes) {
        attributes[attribute.name] = attribute.id;
    }

    (*data)["bufferView"] = getView(primitive.draco->bufferView);
    (*data)["attributes"] = std::move(attributes);
}

void DocumentWriter3D::writeSplats(core::Json& extensions, const GltfMesh3D::Primitive& primitive) const {
    core::Json* splats = ObjectWriter3D::open(extensions, FormatNames3D::kGaussianSplatting, primitive.gaussianSplatting.has_value());
    if (splats == nullptr) {
        return;
    }

    // The extension defines one kernel, which every file names.
    (*splats)["kernel"] = "ellipse";
    (*splats)["colorSpace"] = FormatNames3D::SplatColorSpaces::name(primitive.gaussianSplatting->colorSpace);
    const std::optional<std::size_t>& compressed = primitive.gaussianSplatting->spzBufferView;
    core::Json held = ObjectWriter3D::copyExtensions(splats->value("extensions", core::Json()));
    if (core::Json* compression = ObjectWriter3D::open(held, FormatNames3D::kSpzCompression, compressed.has_value())) {
        (*compression)["bufferView"] = getView(*compressed);
    }

    ObjectWriter3D::set(*splats, "extensions", std::move(held), core::Json::object());
}

void DocumentWriter3D::writePointOctree(core::Json& extensions, const GltfMesh3D::Primitive& primitive) const {
    core::Json* octree = ObjectWriter3D::open(extensions, FormatNames3D::kPointOctree, primitive.octree.has_value());
    if (octree == nullptr) {
        return;
    }

    const math::Vec3& corner = primitive.octree->corner;
    (*octree)["bufferView"] = getView(primitive.octree->bufferView);
    (*octree)["corner"] = {corner.x, corner.y, corner.z};
    (*octree)["size"] = primitive.octree->size;
}

core::Json DocumentWriter3D::writeMesh(const GltfMesh3D& mesh) {
    core::Json object = core::Json::object();
    ObjectWriter3D::setName(object, mesh.name);
    setList(object, "primitives", mesh.primitives, [this](const GltfMesh3D::Primitive& primitive) { return writePrimitive(primitive); });
    ObjectWriter3D::set(object, "weights", ObjectWriter3D::numbers(mesh.weights), core::Json::array());

    core::Json extensions = ObjectWriter3D::copyExtensions(mesh.extensions);
    if (core::Json* manifold = ObjectWriter3D::open(extensions, FormatNames3D::kMeshManifold, mesh.manifold.has_value())) {
        (*manifold)["manifoldPrimitive"] = writePrimitive(mesh.manifold->primitive);
        ObjectWriter3D::setIndex(*manifold, "mergeIndices", mesh.manifold->mergeIndices);
        ObjectWriter3D::setIndex(*manifold, "mergeValues", mesh.manifold->mergeValues);
    }

    objects.finish(object, std::move(extensions), mesh.extras);
    return object;
}

core::Json DocumentWriter3D::writeNode(const GltfNode3D& node) {
    core::Json object = core::Json::object();
    ObjectWriter3D::setName(object, node.name);
    ObjectWriter3D::setIndices(object, "children", node.children);
    ObjectWriter3D::setIndex(object, "camera", node.camera);
    ObjectWriter3D::setIndex(object, "mesh", node.mesh);
    ObjectWriter3D::setIndex(object, "skin", node.skin);
    ObjectWriter3D::set(object, "weights", ObjectWriter3D::numbers(node.weights), core::Json::array());
    if (node.matrix) {
        object["matrix"] = ObjectWriter3D::numbers(node.matrix->values);
    } else {
        ObjectWriter3D::set(object, "translation", ObjectWriter3D::numbers(node.translation), {0.0, 0.0, 0.0});
        ObjectWriter3D::set(object, "rotation", ObjectWriter3D::numbers(node.rotation), {0.0, 0.0, 0.0, 1.0});
        ObjectWriter3D::set(object, "scale", ObjectWriter3D::numbers(node.scale), {1.0, 1.0, 1.0});
    }

    core::Json extensions = ObjectWriter3D::copyExtensions(node.extensions);
    core::Json extras = node.extras;
    writeNodeExtensions(extensions, node);
    if (!node.lodCoverages.empty()) {
        extras[FormatNames3D::kScreenCoverage] = ObjectWriter3D::numbers(node.lodCoverages);
    }

    objects.finish(object, std::move(extensions), extras);
    return object;
}

void DocumentWriter3D::writeNodeExtensions(core::Json& extensions, const GltfNode3D& node) const {
    setFlag(extensions, "KHR_node_visibility", "visible", node.visible);
    setFlag(extensions, "KHR_node_selectability", "selectable", node.selectable);
    setFlag(extensions, "KHR_node_hoverability", "hoverable", node.hoverable);
    if (core::Json* copies = ObjectWriter3D::open(extensions, FormatNames3D::kGpuInstancing, !node.instanceAttributes.empty())) {
        (*copies)["attributes"] = writeAttributes(node.instanceAttributes);
    }

    if (core::Json* lightmap = ObjectWriter3D::open(extensions, FormatNames3D::kLightmap, node.lightMapPlace.has_value() || node.shadowMask.has_value())) {
        if (node.lightMapPlace) {
            (*lightmap)["place"] = ObjectWriter3D::numbers(*node.lightMapPlace);
        }

        if (node.shadowMask) {
            (*lightmap)["shadowMask"] = *node.shadowMask;
        }
    }

    if (core::Json* probes = ObjectWriter3D::open(extensions, FormatNames3D::kLightProbes, node.lightProbes.has_value())) {
        (*probes)["size"] = ObjectWriter3D::numbers(node.lightProbes->size);
        (*probes)["counts"] = node.lightProbes->counts;
        ObjectWriter3D::set(*probes, "blendDistance", ObjectWriter3D::number(node.lightProbes->blendDistance), 1.0);
        (*probes)["harmonics"] = node.lightProbes->harmonics;
        ObjectWriter3D::setIndex(*probes, "weights", node.lightProbes->weights);
    }

    if (core::Json* probe = ObjectWriter3D::open(extensions, FormatNames3D::kReflectionProbe, node.reflectionProbe.has_value())) {
        (*probe)["size"] = ObjectWriter3D::numbers(node.reflectionProbe->size);
        ObjectWriter3D::set(*probe, "captureOffset", ObjectWriter3D::numbers(node.reflectionProbe->captureOffset), {0.0, 0.0, 0.0});
        ObjectWriter3D::set(*probe, "blendDistance", ObjectWriter3D::number(node.reflectionProbe->blendDistance), 0.5);
        (*probe)["resolution"] = node.reflectionProbe->resolution;
        (*probe)["faces"] = node.reflectionProbe->faces;
        ObjectWriter3D::set(*probe, "intensity", ObjectWriter3D::number(node.reflectionProbe->intensity), 1.0);
    }

    if (core::Json* levels = ObjectWriter3D::open(extensions, FormatNames3D::kLod, !node.lods.empty())) {
        (*levels)["ids"] = node.lods;
    }

    if (core::Json* errors = ObjectWriter3D::open(extensions, FormatNames3D::kLodErrors, !node.lodErrors.empty())) {
        (*errors)["errors"] = ObjectWriter3D::numbers(node.lodErrors);
    }

    if (core::Json* light = ObjectWriter3D::open(extensions, FormatNames3D::kLightsPunctual, node.light.has_value())) {
        (*light)["light"] = *node.light;
    }

    if (core::Json* light = ObjectWriter3D::open(extensions, FormatNames3D::kLightProfiles, node.profileLight.has_value())) {
        (*light)["light"] = node.profileLight->profile;
        ObjectWriter3D::set(*light, "multiplier", ObjectWriter3D::number(node.profileLight->multiplier), 1.0);
        ObjectWriter3D::set(*light, "color", ObjectWriter3D::numbers(node.profileLight->color), {1.0, 1.0, 1.0});
    }

    if (core::Json* audio = ObjectWriter3D::open(extensions, FormatNames3D::kAudioEmitter, node.audioEmitter.has_value())) {
        (*audio)["emitter"] = *node.audioEmitter;
    }
}

core::Json DocumentWriter3D::writeSkin(const GltfSkin3D& skin) {
    core::Json object{{"joints", skin.joints}};
    ObjectWriter3D::setName(object, skin.name);
    ObjectWriter3D::setIndex(object, "inverseBindMatrices", skin.inverseBindMatrices);
    ObjectWriter3D::setIndex(object, "skeleton", skin.skeleton);
    objects.finish(object, ObjectWriter3D::copyExtensions(skin.extensions), skin.extras);
    return object;
}

core::Json DocumentWriter3D::writeCamera(const GltfCamera3D& camera) {
    const std::string type(FormatNames3D::CameraTypes::name(camera.type));
    core::Json view = core::Json::object();
    if (camera.type == GltfCamera3D::Type::Perspective) {
        view["yfov"] = ObjectWriter3D::number(camera.perspective.yfov);
        view["znear"] = ObjectWriter3D::number(camera.perspective.znear);
        if (camera.perspective.aspectRatio) {
            view["aspectRatio"] = ObjectWriter3D::number(*camera.perspective.aspectRatio);
        }

        if (camera.perspective.zfar) {
            view["zfar"] = ObjectWriter3D::number(*camera.perspective.zfar);
        }
    } else {
        view["xmag"] = ObjectWriter3D::number(camera.orthographic.xmag);
        view["ymag"] = ObjectWriter3D::number(camera.orthographic.ymag);
        view["znear"] = ObjectWriter3D::number(camera.orthographic.znear);
        view["zfar"] = ObjectWriter3D::number(camera.orthographic.zfar);
    }

    core::Json object{{"type", type}, {type, std::move(view)}};
    ObjectWriter3D::setName(object, camera.name);
    objects.finish(object, ObjectWriter3D::copyExtensions(camera.extensions), camera.extras);
    return object;
}

core::Json DocumentWriter3D::writeAnimation(const GltfAnimation3D& animation) {
    core::Json object = core::Json::object();
    ObjectWriter3D::setName(object, animation.name);
    setList(object, "channels", animation.channels, [this](const GltfAnimation3D::Channel& channel) { return writeChannel(channel); });
    // clang-format off
    setList(object, "samplers", animation.samplers, [this](const GltfAnimation3D::Sampler& sampler) {
        core::Json item{{"input", sampler.input}, {"output", sampler.output}};
        ObjectWriter3D::set(item, "interpolation", FormatNames3D::Interpolations::name(sampler.interpolation), FormatNames3D::Interpolations::name(animation::Interpolation::Linear));
        objects.finish(item, ObjectWriter3D::copyExtensions(sampler.extensions), sampler.extras);
        return item;
    });
    // clang-format on
    objects.finish(object, ObjectWriter3D::copyExtensions(animation.extensions), animation.extras);
    return object;
}

core::Json DocumentWriter3D::writeChannel(const GltfAnimation3D::Channel& channel) {
    core::Json target{{"path", FormatNames3D::Paths::name(channel.path)}};
    ObjectWriter3D::setIndex(target, "node", channel.node);
    core::Json extensions = ObjectWriter3D::copyExtensions(channel.targetExtensions);
    if (core::Json* pointer = ObjectWriter3D::open(extensions, FormatNames3D::kAnimationPointer, channel.path == GltfAnimation3D::Path::Pointer)) {
        (*pointer)["pointer"] = channel.pointer;
    }

    objects.finish(target, std::move(extensions), channel.targetExtras);
    core::Json object{{"sampler", channel.sampler}, {"target", std::move(target)}};
    objects.finish(object, ObjectWriter3D::copyExtensions(channel.extensions), channel.extras);
    return object;
}

core::Json DocumentWriter3D::writeScene(const GltfScene3D& scene) {
    core::Json object = core::Json::object();
    ObjectWriter3D::setName(object, scene.name);
    ObjectWriter3D::setIndices(object, "nodes", scene.nodes);
    core::Json extensions = ObjectWriter3D::copyExtensions(scene.extensions);
    if (core::Json* light = ObjectWriter3D::open(extensions, FormatNames3D::kImageLights, scene.imageLight.has_value())) {
        (*light)["light"] = *scene.imageLight;
    }

    if (core::Json* audio = ObjectWriter3D::open(extensions, FormatNames3D::kAudioEmitter, !scene.audioEmitters.empty())) {
        (*audio)["emitters"] = scene.audioEmitters;
    }

    objects.finish(object, std::move(extensions), scene.extras);
    return object;
}

core::Json DocumentWriter3D::writeLight(const GltfLight3D& light) {
    core::Json object{{"type", FormatNames3D::LightTypes::name(light.type)}};
    ObjectWriter3D::setName(object, light.name);
    ObjectWriter3D::set(object, "color", ObjectWriter3D::numbers(light.color), {1.0, 1.0, 1.0});
    ObjectWriter3D::set(object, "intensity", ObjectWriter3D::number(light.intensity), 1.0);
    if (light.range) {
        object["range"] = ObjectWriter3D::number(*light.range);
    }

    if (light.type == GltfLight3D::Type::Spot) {
        core::Json spot{{"outerConeAngle", ObjectWriter3D::number(light.spot.outerConeAngle)}};
        ObjectWriter3D::set(spot, "innerConeAngle", ObjectWriter3D::number(light.spot.innerConeAngle), 0.0);
        object["spot"] = std::move(spot);
    }

    objects.finish(object, ObjectWriter3D::copyExtensions(light.extensions), light.extras);
    return object;
}

core::Json DocumentWriter3D::writeImageLight(const GltfImageLight3D& light) {
    core::Json object{{"specularImageSize", light.specularImageSize}, {"specularImages", light.specularImages}};
    ObjectWriter3D::setName(object, light.name);
    ObjectWriter3D::set(object, "rotation", ObjectWriter3D::numbers(light.rotation), {0.0, 0.0, 0.0, 1.0});
    ObjectWriter3D::set(object, "intensity", ObjectWriter3D::number(light.intensity), 1.0);
    for (const math::Vec3 coefficient : light.irradianceCoefficients) {
        object["irradianceCoefficients"].push_back(ObjectWriter3D::numbers(coefficient));
    }

    objects.finish(object, ObjectWriter3D::copyExtensions(light.extensions), light.extras);
    return object;
}

// A video in a file beside the document stays there, since it streams from the package while it plays, and so does a sound, which may lack the media type that a buffer view needs.
core::Json DocumentWriter3D::writeVideo(std::size_t index) {
    const GltfVideo3D& video = document.videos[index];
    core::Json object = core::Json::object();
    ObjectWriter3D::setName(object, video.name);
    ObjectWriter3D::set(object, "mimeType", video.mimeType, "");
    if (video.storage == GltfBuffer3D::Storage::File) {
        object["uri"] = video.uri;
    } else {
        object["bufferView"] = video.bufferView ? getView(*video.bufferView) : buffers.add(document.getVideoBytes(index));
    }

    objects.finish(object, ObjectWriter3D::copyExtensions(video.extensions), video.extras);
    return object;
}

core::Json DocumentWriter3D::writeLightProfile(std::size_t index) {
    const GltfLightProfile3D& profile = document.lightProfiles[index];
    core::Json object{{"mimeType", GltfLightProfile3D::kMimeType}, {"bufferView", profile.bufferView ? getView(*profile.bufferView) : buffers.add(document.getLightProfileBytes(index))}};
    ObjectWriter3D::setName(object, profile.name);
    objects.finish(object, ObjectWriter3D::copyExtensions(profile.extensions), profile.extras);
    return object;
}

core::Json DocumentWriter3D::writeAudioClip(std::size_t index) {
    const GltfAudioClip3D& clip = document.audioClips[index];
    core::Json object = core::Json::object();
    ObjectWriter3D::setName(object, clip.name);
    ObjectWriter3D::set(object, "mimeType", clip.mimeType, "");
    if (clip.storage == GltfBuffer3D::Storage::File) {
        object["uri"] = clip.uri;
    } else {
        object["bufferView"] = clip.bufferView ? getView(*clip.bufferView) : buffers.add(document.getAudioBytes(index));
    }

    objects.finish(object, ObjectWriter3D::copyExtensions(clip.extensions), clip.extras);
    return object;
}

core::Json DocumentWriter3D::writeAudioSource(const GltfAudioSource3D& source) {
    core::Json object{{"audio", source.clip}};
    ObjectWriter3D::setName(object, source.name);
    ObjectWriter3D::set(object, "gain", ObjectWriter3D::number(source.gain), 1.0);
    ObjectWriter3D::set(object, "loop", source.loop, false);
    ObjectWriter3D::set(object, "autoPlay", source.autoPlay, false);
    core::Json extensions = ObjectWriter3D::copyExtensions(source.extensions);
    const GltfAudioSource3D::Playback& playback = source.playback;
    if (core::Json* values = ObjectWriter3D::open(extensions, FormatNames3D::kAudioGraph, extensions.contains(FormatNames3D::kAudioGraph) || playback != GltfAudioSource3D::Playback{})) {
        ObjectWriter3D::set(*values, "loopStart", ObjectWriter3D::number(playback.loopStart), 0.0);
        ObjectWriter3D::set(*values, "loopEnd", ObjectWriter3D::number(playback.loopEnd), 0.0);
        ObjectWriter3D::set(*values, "offset", ObjectWriter3D::number(playback.offset), 0.0);
        ObjectWriter3D::set(*values, "when", ObjectWriter3D::number(playback.when), 0.0);
        ObjectWriter3D::set(*values, "duration", playback.duration ? ObjectWriter3D::number(*playback.duration) : core::Json(), core::Json());
        ObjectWriter3D::set(*values, "playbackRate", ObjectWriter3D::number(playback.playbackRate), 1.0);
        ObjectWriter3D::set(*values, "priority", playback.priority, 128);
        ObjectWriter3D::set(*values, "state", playback.state ? core::EnumNames<GltfAudioSource3D::State>::name(*playback.state) : "", "");
        ObjectWriter3D::set(*values, "channelInterpretation", core::EnumNames<audio::SoundGraph::ChannelInterpretation>::name(playback.channelInterpretation), core::EnumNames<audio::SoundGraph::ChannelInterpretation>::name(audio::SoundGraph::ChannelInterpretation::Speakers));
    }

    objects.finish(object, std::move(extensions), source.extras);
    return object;
}

core::Json DocumentWriter3D::writeAudioEmitter(const GltfAudioEmitter3D& emitter) {
    core::Json object{{"type", emitter.positional ? "positional" : "global"}};
    ObjectWriter3D::setName(object, emitter.name);
    ObjectWriter3D::set(object, "gain", ObjectWriter3D::number(emitter.gain), 1.0);
    ObjectWriter3D::setIndices(object, "sources", emitter.sources);
    if (emitter.positional) {
        using Model = audio::SpatializerClient::DistanceModel;
        const audio::Emitter::Cone& cone = emitter.positional->cone;
        const audio::Emitter::Falloff& falloff = emitter.positional->falloff;
        core::Json positional = core::Json::object();
        ObjectWriter3D::set(positional, "coneInnerAngle", ObjectWriter3D::number(cone.innerAngle), ObjectWriter3D::number(math::Math::kTau));
        ObjectWriter3D::set(positional, "coneOuterAngle", ObjectWriter3D::number(cone.outerAngle), ObjectWriter3D::number(math::Math::kTau));
        ObjectWriter3D::set(positional, "coneOuterGain", ObjectWriter3D::number(cone.outerGain), 0.0);
        ObjectWriter3D::set(positional, "distanceModel", core::EnumNames<Model>::name(falloff.model), core::EnumNames<Model>::name(Model::Inverse));
        ObjectWriter3D::set(positional, "maxDistance", std::isfinite(falloff.maxDistance) ? ObjectWriter3D::number(falloff.maxDistance) : core::Json(0.0), 0.0);
        ObjectWriter3D::set(positional, "refDistance", ObjectWriter3D::number(falloff.minDistance), 1.0);
        ObjectWriter3D::set(positional, "rolloffFactor", ObjectWriter3D::number(falloff.rolloff), 1.0);
        ObjectWriter3D::set(object, "positional", std::move(positional), core::Json::object());
    }

    objects.finish(object, ObjectWriter3D::copyExtensions(emitter.extensions), emitter.extras);
    return object;
}

void DocumentWriter3D::writeAudio(core::Json& extensions) {
    const bool used = !document.audioClips.empty() || !document.audioSources.empty() || !document.audioEmitters.empty();
    if (core::Json* audio = ObjectWriter3D::open(extensions, FormatNames3D::kAudioEmitter, used)) {
        core::Json clips = core::Json::array();
        for (std::size_t index = 0; index < document.audioClips.size(); ++index) {
            clips.push_back(writeAudioClip(index));
        }

        ObjectWriter3D::set(*audio, "audio", std::move(clips), core::Json::array());
        setList(*audio, "sources", document.audioSources, [this](const GltfAudioSource3D& source) { return writeAudioSource(source); });
        setList(*audio, "emitters", document.audioEmitters, [this](const GltfAudioEmitter3D& emitter) { return writeAudioEmitter(emitter); });
    }

    if (core::Json* audio = ObjectWriter3D::open(extensions, FormatNames3D::kAudioGraph, !document.audioGraphs.empty())) {
        const core::Json source = audio->contains("graphs") ? (*audio)["graphs"] : core::Json::array();
        core::Json graphs = core::Json::array();
        for (std::size_t index = 0; index < document.audioGraphs.size(); ++index) {
            graphs.push_back(AudioGraphWriter3D::write(document.audioGraphs[index], index < source.size() ? source[index] : core::Json()));
        }

        (*audio)["graphs"] = std::move(graphs);
    }
}

core::Json DocumentWriter3D::writeDocumentExtensions() {
    core::Json extensions = ObjectWriter3D::copyExtensions(document.extensions);
    if (core::Json* lights = ObjectWriter3D::open(extensions, FormatNames3D::kLightsPunctual, !document.lights.empty())) {
        setList(*lights, "lights", document.lights, [this](const GltfLight3D& light) { return writeLight(light); });
    }

    if (core::Json* lights = ObjectWriter3D::open(extensions, FormatNames3D::kImageLights, !document.imageLights.empty())) {
        setList(*lights, "lights", document.imageLights, [this](const GltfImageLight3D& light) { return writeImageLight(light); });
    }

    if (core::Json* profiles = ObjectWriter3D::open(extensions, FormatNames3D::kLightProfiles, !document.lightProfiles.empty())) {
        core::Json list = core::Json::array();
        for (std::size_t index = 0; index < document.lightProfiles.size(); ++index) {
            list.push_back(writeLightProfile(index));
        }

        (*profiles)["lights"] = std::move(list);
    }

    if (core::Json* videos = ObjectWriter3D::open(extensions, FormatNames3D::kTextureVideo, !document.videos.empty())) {
        core::Json list = core::Json::array();
        for (std::size_t index = 0; index < document.videos.size(); ++index) {
            list.push_back(writeVideo(index));
        }

        (*videos)["videos"] = std::move(list);
    }

    writeAudio(extensions);
    if (core::Json* variants = ObjectWriter3D::open(extensions, FormatNames3D::kMaterialsVariants, !document.variants.empty())) {
        setList(*variants, "variants", document.variants, [](const std::string& name) { return core::Json{{"name", name}}; });
    }

    if (core::Json* interactivity = ObjectWriter3D::open(extensions, FormatNames3D::kInteractivity, !document.behaviors.empty())) {
        const core::Json source = interactivity->contains("graphs") ? (*interactivity)["graphs"] : core::Json::array();
        core::Json graphs = core::Json::array();
        for (std::size_t index = 0; index < document.behaviors.size(); ++index) {
            graphs.push_back(BehaviorWriter3D::write(document.behaviors[index], index < source.size() ? source[index] : core::Json()));
        }

        (*interactivity)["graphs"] = std::move(graphs);
        if (document.behavior != 0 || interactivity->contains("graph")) {
            (*interactivity)["graph"] = document.behavior;
        }
    }

    if (core::Json* packets = ObjectWriter3D::open(extensions, FormatNames3D::kXmp, !document.xmpPackets.empty())) {
        (*packets)["packets"] = document.xmpPackets;
    }

    return extensions;
}

// The extensions keep the order of the document, and those that the document did not list follow in alphabetical order.
void DocumentWriter3D::writeExtensionLists(core::Json& root) const {
    const auto& carried = objects.getExtensions();
    // clang-format off
    const auto stays = [&carried](const std::string& name) {
        return carried.contains(name) || std::ranges::find(kHeldExtensions, name) == kHeldExtensions.end();
    };
    const auto join = [&stays](const std::vector<std::string>& listed, const auto& added) {
        std::vector<std::string> names;
        std::ranges::copy_if(listed, std::back_inserter(names), stays);
        for (const std::string& name : added) {
            if (std::ranges::find(names, name) == names.end()) {
                names.push_back(name);
            }
        }

        return names;
    };
    // clang-format on
    std::set<std::string> needed = required;
    needed.insert(buffers.getRequiredExtensions().begin(), buffers.getRequiredExtensions().end());
    ObjectWriter3D::set(root, "extensionsUsed", join(document.extensionsUsed, carried), core::Json::array());
    ObjectWriter3D::set(root, "extensionsRequired", join(document.extensionsRequired, needed), core::Json::array());
}

core::Json DocumentWriter3D::writeAttributes(const std::vector<GltfMesh3D::Attribute>& attributes) {
    core::Json object = core::Json::object();
    for (const GltfMesh3D::Attribute& attribute : attributes) {
        object[attribute.name] = attribute.accessor;
    }

    return object;
}

void DocumentWriter3D::setFlag(core::Json& extensions, std::string_view extension, std::string_view key, bool value) {
    if (value && !extensions.contains(extension)) {
        return;
    }

    (*ObjectWriter3D::open(extensions, extension, true))[key] = value;
}

std::size_t DocumentWriter3D::getView(std::size_t view) const {
    return buffers.findView(view).value();
}

} // namespace haylen::gltf
