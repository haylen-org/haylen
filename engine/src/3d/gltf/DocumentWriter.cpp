#include "3d/gltf/DocumentWriter.hpp"

#include <algorithm>
#include <cmath>
#include <ranges>
#include <stdexcept>
#include <string>
#include <utility>

#include "3d/gltf/AudioGraphWriter.hpp"
#include "3d/gltf/BehaviorWriter.hpp"
#include "3d/gltf/FormatNames.hpp"
#include "3d/gltf/MaterialWriter.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::gltf {

DocumentWriter::DocumentWriter(const Document& source) : document(source), buffers(source) {}

core::Json DocumentWriter::write() {
    core::Json root{{"asset", writeAsset()}};
    setList(root, "nodes", document.nodes, [this](const Node& node) { return writeNode(node); });
    setList(root, "meshes", document.meshes, [this](const Mesh& mesh) { return writeMesh(mesh); });
    setList(root, "materials", document.materials, [this](const Material& material) { return MaterialWriter::write(material, objects); });
    setList(root, "textures", document.textures, [this](const Texture& texture) { return writeTexture(texture); });
    setList(root, "samplers", document.samplers, [this](const Sampler& sampler) { return writeSampler(sampler); });
    setList(root, "cameras", document.cameras, [this](const Camera& camera) { return writeCamera(camera); });
    setList(root, "skins", document.skins, [this](const Skin& skin) { return writeSkin(skin); });
    setList(root, "scenes", document.scenes, [this](const Scene& scene) { return writeScene(scene); });
    setList(root, "accessors", document.accessors, [this](const Accessor& accessor) { return writeAccessor(accessor); });
    ObjectWriter::setIndex(root, "scene", document.scene);

    core::Json animations = core::Json::array();
    for (const Animation& animation : document.animations) {
        if (!animation.channels.empty()) {
            animations.push_back(writeAnimation(animation));
        }
    }

    core::Json images = core::Json::array();
    for (std::size_t index = 0; index < document.images.size(); ++index) {
        images.push_back(writeImage(index));
    }

    ObjectWriter::set(root, "animations", std::move(animations), core::Json::array());
    ObjectWriter::set(root, "images", std::move(images), core::Json::array());
    objects.finish(root, writeDocumentExtensions(), document.extras);

    // The images, the videos, the sounds and the light profiles add buffer views, so the views and the buffers come after them, and the lists of extensions after every object.
    ObjectWriter::set(root, "bufferViews", buffers.writeViews(objects), core::Json::array());
    ObjectWriter::set(root, "buffers", buffers.writeBuffers(objects), core::Json::array());
    writeExtensionLists(root);
    return root;
}

core::Json DocumentWriter::writeAsset() {
    core::Json asset{{"version", document.asset.version.empty() ? "2.0" : document.asset.version}};
    ObjectWriter::set(asset, "minVersion", document.asset.minVersion, "");
    ObjectWriter::set(asset, "generator", document.asset.generator, "");
    ObjectWriter::set(asset, "copyright", document.asset.copyright, "");
    objects.finish(asset, ObjectWriter::copyExtensions(document.asset.extensions), document.asset.extras);
    return asset;
}

core::Json DocumentWriter::writeImage(std::size_t index) {
    const Image& image = document.images[index];
    if (image.mimeType.empty()) {
        throw std::invalid_argument("The image " + std::to_string(index) + " of the model \"" + document.file + "\" is in a format that a glTF file cannot hold. Use a PNG, JPEG, WebP or KTX2 image.");
    }

    core::Json object{{"mimeType", image.mimeType}, {"bufferView", image.bufferView ? getView(*image.bufferView) : buffers.add(document.getImageBytes(index))}};
    ObjectWriter::setName(object, image.name);
    objects.finish(object, ObjectWriter::copyExtensions(image.extensions), image.extras);

    // A file that holds an image of a format that an extension brings lists the extension, whether a texture reads the image or not.
    if (const FormatNames::ImageSource* kind = FormatNames::findImageSource(image.mimeType)) {
        objects.addExtension(kind->extension);
    }

    return object;
}

core::Json DocumentWriter::writeSampler(const Sampler& sampler) {
    core::Json object = core::Json::object();
    ObjectWriter::setName(object, sampler.name);
    if (sampler.magFilter) {
        object["magFilter"] = FormatNames::getFilterCode(*sampler.magFilter);
    }

    if (sampler.minFilter) {
        object["minFilter"] = FormatNames::getFilterCode(*sampler.minFilter);
    }

    const std::uint64_t repeat = FormatNames::getWrapCode(Sampler::Wrap::Repeat);
    ObjectWriter::set(object, "wrapS", FormatNames::getWrapCode(sampler.wrapS), repeat);
    ObjectWriter::set(object, "wrapT", FormatNames::getWrapCode(sampler.wrapT), repeat);
    objects.finish(object, ObjectWriter::copyExtensions(sampler.extensions), sampler.extras);
    return object;
}

// The media type of each image decides which key of its texture names it, since the build of an app may encode any file beside a model into a KTX2 image. A key whose image still has its type keeps it, the image that the texture shows moves to the key of its type, and a fallback that no key takes any longer goes, so the texture shows the same image in the written file.
core::Json DocumentWriter::writeTexture(const Texture& texture) {
    core::Json object = core::Json::object();
    core::Json extensions = ObjectWriter::copyExtensions(texture.extensions);
    ObjectWriter::setName(object, texture.name);
    ObjectWriter::setIndex(object, "sampler", texture.sampler);

    const std::optional<std::size_t> shown = texture.getImage();
    for (const std::optional<std::size_t> image : {shown, texture.source}) {
        if (image && !object.contains("source") && FormatNames::findImageSource(document.images.at(*image).mimeType) == nullptr) {
            object["source"] = *image;
        }
    }

    for (const FormatNames::ImageSource& kind : FormatNames::kImageSources) {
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
    const FormatNames::ImageSource* needed = shown && !object.contains("source") ? FormatNames::findImageSource(document.images.at(*shown).mimeType) : nullptr;
    if (needed != nullptr) {
        required.emplace(needed->extension);
    }

    // A texture that shows a video alone has nothing to show in a reader without the extension.
    if (core::Json* video = ObjectWriter::open(extensions, FormatNames::kTextureVideo, texture.video.has_value())) {
        (*video)["source"] = texture.video->source;
        ObjectWriter::set(*video, "playhead", ObjectWriter::number(texture.video->playhead), 0.0);
        ObjectWriter::set(*video, "autoplay", texture.video->autoplay, false);
        ObjectWriter::set(*video, "loop", texture.video->loop, false);
        if (!shown) {
            required.emplace(FormatNames::kTextureVideo);
        }
    }

    objects.finish(object, std::move(extensions), texture.extras);
    return object;
}

// An accessor that Draco data fills names no buffer view, since the file holds its elements compressed alone.
core::Json DocumentWriter::writeAccessor(const Accessor& accessor) {
    core::Json object{{"componentType", FormatNames::getComponentTypeCode(accessor.componentType)}, {"count", accessor.count}, {"type", FormatNames::AccessorTypes::name(accessor.type)}};
    ObjectWriter::setName(object, accessor.name);
    ObjectWriter::set(object, "normalized", accessor.normalized, false);
    const std::optional<std::size_t> view = accessor.bufferView ? buffers.findView(*accessor.bufferView) : std::nullopt;
    if (view) {
        object["bufferView"] = *view;
        ObjectWriter::set(object, "byteOffset", accessor.byteOffset, 0);
    } else if (accessor.bufferView) {
        required.emplace("KHR_draco_mesh_compression");
    }

    // clang-format off
    const auto writeBounds = [&accessor](const std::vector<double>& bounds) {
        core::Json list = core::Json::array();
        for (const double bound : bounds) {
            switch (accessor.componentType) {
            case Accessor::ComponentType::Double:
                list.push_back(bound);
                break;
            case Accessor::ComponentType::Float:
                list.push_back(ObjectWriter::number(static_cast<float>(bound)));
                break;
            default:
                list.push_back(static_cast<std::int64_t>(bound));
                break;
            }
        }

        return list;
    };
    // clang-format on
    ObjectWriter::set(object, "min", writeBounds(accessor.min), core::Json::array());
    ObjectWriter::set(object, "max", writeBounds(accessor.max), core::Json::array());
    if (accessor.sparse) {
        object["sparse"] = writeSparse(*accessor.sparse);
    }

    objects.finish(object, ObjectWriter::copyExtensions(accessor.extensions), accessor.extras);
    return object;
}

core::Json DocumentWriter::writeSparse(const Accessor::Sparse& sparse) {
    core::Json indices{{"bufferView", getView(sparse.indicesBufferView)}, {"componentType", FormatNames::getComponentTypeCode(sparse.indicesComponentType)}};
    core::Json values{{"bufferView", getView(sparse.valuesBufferView)}};
    ObjectWriter::set(indices, "byteOffset", sparse.indicesByteOffset, 0);
    ObjectWriter::set(values, "byteOffset", sparse.valuesByteOffset, 0);
    core::Json object{{"count", sparse.count}, {"indices", std::move(indices)}, {"values", std::move(values)}};
    objects.finish(object, ObjectWriter::copyExtensions(sparse.extensions), sparse.extras);
    return object;
}

core::Json DocumentWriter::writePrimitive(const Mesh::Primitive& primitive) {
    core::Json object{{"attributes", writeAttributes(primitive.attributes)}};
    ObjectWriter::setIndex(object, "indices", primitive.indices);
    ObjectWriter::setIndex(object, "material", primitive.material);
    ObjectWriter::set(object, "mode", static_cast<int>(primitive.mode), static_cast<int>(Mesh::Primitive::Mode::Triangles));
    setList(object, "targets", primitive.targets, [](const std::vector<Mesh::Attribute>& target) { return writeAttributes(target); });

    core::Json extensions = ObjectWriter::copyExtensions(primitive.extensions);
    writeDraco(extensions, primitive);
    writeSplats(extensions, primitive);
    writePointOctree(extensions, primitive);
    if (core::Json* variants = ObjectWriter::open(extensions, FormatNames::kMaterialsVariants, !primitive.variantMaterials.empty())) {
        // clang-format off
        setList(*variants, "mappings", primitive.variantMaterials, [](const Mesh::Primitive::VariantMaterial& mapping) {
            core::Json item{{"material", mapping.material}, {"variants", mapping.variants}};
            ObjectWriter::setName(item, mapping.name);
            return item;
        });
        // clang-format on
    }

    objects.finish(object, std::move(extensions), primitive.extras);
    return object;
}

void DocumentWriter::writeDraco(core::Json& extensions, const Mesh::Primitive& primitive) const {
    core::Json* data = ObjectWriter::open(extensions, "KHR_draco_mesh_compression", primitive.draco.has_value());
    if (data == nullptr) {
        return;
    }

    core::Json attributes = core::Json::object();
    for (const Mesh::Primitive::Draco::Attribute& attribute : primitive.draco->attributes) {
        attributes[attribute.name] = attribute.id;
    }

    (*data)["bufferView"] = getView(primitive.draco->bufferView);
    (*data)["attributes"] = std::move(attributes);
}

void DocumentWriter::writeSplats(core::Json& extensions, const Mesh::Primitive& primitive) const {
    core::Json* splats = ObjectWriter::open(extensions, FormatNames::kGaussianSplatting, primitive.gaussianSplatting.has_value());
    if (splats == nullptr) {
        return;
    }

    // The extension defines one kernel, which every file names.
    (*splats)["kernel"] = "ellipse";
    (*splats)["colorSpace"] = FormatNames::SplatColorSpaces::name(primitive.gaussianSplatting->colorSpace);
    const std::optional<std::size_t>& compressed = primitive.gaussianSplatting->spzBufferView;
    core::Json held = ObjectWriter::copyExtensions(splats->value("extensions", core::Json()));
    if (core::Json* compression = ObjectWriter::open(held, FormatNames::kSpzCompression, compressed.has_value())) {
        (*compression)["bufferView"] = getView(*compressed);
    }

    ObjectWriter::set(*splats, "extensions", std::move(held), core::Json::object());
}

void DocumentWriter::writePointOctree(core::Json& extensions, const Mesh::Primitive& primitive) const {
    core::Json* octree = ObjectWriter::open(extensions, FormatNames::kPointOctree, primitive.octree.has_value());
    if (octree == nullptr) {
        return;
    }

    const math::Vec3& corner = primitive.octree->corner;
    (*octree)["bufferView"] = getView(primitive.octree->bufferView);
    (*octree)["corner"] = {corner.x, corner.y, corner.z};
    (*octree)["size"] = primitive.octree->size;
}

core::Json DocumentWriter::writeMesh(const Mesh& mesh) {
    core::Json object = core::Json::object();
    ObjectWriter::setName(object, mesh.name);
    setList(object, "primitives", mesh.primitives, [this](const Mesh::Primitive& primitive) { return writePrimitive(primitive); });
    ObjectWriter::set(object, "weights", ObjectWriter::numbers(mesh.weights), core::Json::array());

    core::Json extensions = ObjectWriter::copyExtensions(mesh.extensions);
    if (core::Json* manifold = ObjectWriter::open(extensions, FormatNames::kMeshManifold, mesh.manifold.has_value())) {
        (*manifold)["manifoldPrimitive"] = writePrimitive(mesh.manifold->primitive);
        ObjectWriter::setIndex(*manifold, "mergeIndices", mesh.manifold->mergeIndices);
        ObjectWriter::setIndex(*manifold, "mergeValues", mesh.manifold->mergeValues);
    }

    objects.finish(object, std::move(extensions), mesh.extras);
    return object;
}

core::Json DocumentWriter::writeNode(const Node& node) {
    core::Json object = core::Json::object();
    ObjectWriter::setName(object, node.name);
    ObjectWriter::setIndices(object, "children", node.children);
    ObjectWriter::setIndex(object, "camera", node.camera);
    ObjectWriter::setIndex(object, "mesh", node.mesh);
    ObjectWriter::setIndex(object, "skin", node.skin);
    ObjectWriter::set(object, "weights", ObjectWriter::numbers(node.weights), core::Json::array());
    if (node.matrix) {
        object["matrix"] = ObjectWriter::numbers(node.matrix->values);
    } else {
        ObjectWriter::set(object, "translation", ObjectWriter::numbers(node.translation), {0.0, 0.0, 0.0});
        ObjectWriter::set(object, "rotation", ObjectWriter::numbers(node.rotation), {0.0, 0.0, 0.0, 1.0});
        ObjectWriter::set(object, "scale", ObjectWriter::numbers(node.scale), {1.0, 1.0, 1.0});
    }

    core::Json extensions = ObjectWriter::copyExtensions(node.extensions);
    core::Json extras = node.extras;
    writeNodeExtensions(extensions, node);
    if (!node.lodCoverages.empty()) {
        extras[FormatNames::kScreenCoverage] = ObjectWriter::numbers(node.lodCoverages);
    }

    objects.finish(object, std::move(extensions), extras);
    return object;
}

void DocumentWriter::writeNodeExtensions(core::Json& extensions, const Node& node) const {
    setFlag(extensions, "KHR_node_visibility", "visible", node.visible);
    setFlag(extensions, "KHR_node_selectability", "selectable", node.selectable);
    setFlag(extensions, "KHR_node_hoverability", "hoverable", node.hoverable);
    if (core::Json* copies = ObjectWriter::open(extensions, FormatNames::kGpuInstancing, !node.instanceAttributes.empty())) {
        (*copies)["attributes"] = writeAttributes(node.instanceAttributes);
    }

    if (core::Json* lightmap = ObjectWriter::open(extensions, FormatNames::kLightmap, node.lightMapPlace.has_value() || node.shadowMask.has_value())) {
        if (node.lightMapPlace) {
            (*lightmap)["place"] = ObjectWriter::numbers(*node.lightMapPlace);
        }

        if (node.shadowMask) {
            (*lightmap)["shadowMask"] = *node.shadowMask;
        }
    }

    if (core::Json* probes = ObjectWriter::open(extensions, FormatNames::kLightProbes, node.lightProbes.has_value())) {
        (*probes)["size"] = ObjectWriter::numbers(node.lightProbes->size);
        (*probes)["counts"] = node.lightProbes->counts;
        ObjectWriter::set(*probes, "blendDistance", ObjectWriter::number(node.lightProbes->blendDistance), 1.0);
        (*probes)["harmonics"] = node.lightProbes->harmonics;
        ObjectWriter::setIndex(*probes, "weights", node.lightProbes->weights);
    }

    if (core::Json* probe = ObjectWriter::open(extensions, FormatNames::kReflectionProbe, node.reflectionProbe.has_value())) {
        (*probe)["size"] = ObjectWriter::numbers(node.reflectionProbe->size);
        ObjectWriter::set(*probe, "captureOffset", ObjectWriter::numbers(node.reflectionProbe->captureOffset), {0.0, 0.0, 0.0});
        ObjectWriter::set(*probe, "blendDistance", ObjectWriter::number(node.reflectionProbe->blendDistance), 0.5);
        (*probe)["resolution"] = node.reflectionProbe->resolution;
        (*probe)["faces"] = node.reflectionProbe->faces;
        ObjectWriter::set(*probe, "intensity", ObjectWriter::number(node.reflectionProbe->intensity), 1.0);
    }

    if (core::Json* levels = ObjectWriter::open(extensions, FormatNames::kLod, !node.lods.empty())) {
        (*levels)["ids"] = node.lods;
    }

    if (core::Json* light = ObjectWriter::open(extensions, FormatNames::kLightsPunctual, node.light.has_value())) {
        (*light)["light"] = *node.light;
    }

    if (core::Json* light = ObjectWriter::open(extensions, FormatNames::kLightProfiles, node.profileLight.has_value())) {
        (*light)["light"] = node.profileLight->profile;
        ObjectWriter::set(*light, "multiplier", ObjectWriter::number(node.profileLight->multiplier), 1.0);
        ObjectWriter::set(*light, "color", ObjectWriter::numbers(node.profileLight->color), {1.0, 1.0, 1.0});
    }

    if (core::Json* audio = ObjectWriter::open(extensions, FormatNames::kAudioEmitter, node.audioEmitter.has_value())) {
        (*audio)["emitter"] = *node.audioEmitter;
    }
}

core::Json DocumentWriter::writeSkin(const Skin& skin) {
    core::Json object{{"joints", skin.joints}};
    ObjectWriter::setName(object, skin.name);
    ObjectWriter::setIndex(object, "inverseBindMatrices", skin.inverseBindMatrices);
    ObjectWriter::setIndex(object, "skeleton", skin.skeleton);
    objects.finish(object, ObjectWriter::copyExtensions(skin.extensions), skin.extras);
    return object;
}

core::Json DocumentWriter::writeCamera(const Camera& camera) {
    const std::string type(FormatNames::CameraTypes::name(camera.type));
    core::Json view = core::Json::object();
    if (camera.type == Camera::Type::Perspective) {
        view["yfov"] = ObjectWriter::number(camera.perspective.yfov);
        view["znear"] = ObjectWriter::number(camera.perspective.znear);
        if (camera.perspective.aspectRatio) {
            view["aspectRatio"] = ObjectWriter::number(*camera.perspective.aspectRatio);
        }

        if (camera.perspective.zfar) {
            view["zfar"] = ObjectWriter::number(*camera.perspective.zfar);
        }
    } else {
        view["xmag"] = ObjectWriter::number(camera.orthographic.xmag);
        view["ymag"] = ObjectWriter::number(camera.orthographic.ymag);
        view["znear"] = ObjectWriter::number(camera.orthographic.znear);
        view["zfar"] = ObjectWriter::number(camera.orthographic.zfar);
    }

    core::Json object{{"type", type}, {type, std::move(view)}};
    ObjectWriter::setName(object, camera.name);
    objects.finish(object, ObjectWriter::copyExtensions(camera.extensions), camera.extras);
    return object;
}

core::Json DocumentWriter::writeAnimation(const Animation& animation) {
    core::Json object = core::Json::object();
    ObjectWriter::setName(object, animation.name);
    setList(object, "channels", animation.channels, [this](const Animation::Channel& channel) { return writeChannel(channel); });
    // clang-format off
    setList(object, "samplers", animation.samplers, [this](const Animation::Sampler& sampler) {
        core::Json item{{"input", sampler.input}, {"output", sampler.output}};
        ObjectWriter::set(item, "interpolation", FormatNames::Interpolations::name(sampler.interpolation), FormatNames::Interpolations::name(animation::Interpolation::Linear));
        objects.finish(item, ObjectWriter::copyExtensions(sampler.extensions), sampler.extras);
        return item;
    });
    // clang-format on
    objects.finish(object, ObjectWriter::copyExtensions(animation.extensions), animation.extras);
    return object;
}

core::Json DocumentWriter::writeChannel(const Animation::Channel& channel) {
    core::Json target{{"path", FormatNames::Paths::name(channel.path)}};
    ObjectWriter::setIndex(target, "node", channel.node);
    core::Json extensions = ObjectWriter::copyExtensions(channel.targetExtensions);
    if (core::Json* pointer = ObjectWriter::open(extensions, FormatNames::kAnimationPointer, channel.path == Animation::Path::Pointer)) {
        (*pointer)["pointer"] = channel.pointer;
    }

    objects.finish(target, std::move(extensions), channel.targetExtras);
    core::Json object{{"sampler", channel.sampler}, {"target", std::move(target)}};
    objects.finish(object, ObjectWriter::copyExtensions(channel.extensions), channel.extras);
    return object;
}

core::Json DocumentWriter::writeScene(const Scene& scene) {
    core::Json object = core::Json::object();
    ObjectWriter::setName(object, scene.name);
    ObjectWriter::setIndices(object, "nodes", scene.nodes);
    core::Json extensions = ObjectWriter::copyExtensions(scene.extensions);
    if (core::Json* light = ObjectWriter::open(extensions, FormatNames::kImageLights, scene.imageLight.has_value())) {
        (*light)["light"] = *scene.imageLight;
    }

    if (core::Json* audio = ObjectWriter::open(extensions, FormatNames::kAudioEmitter, !scene.audioEmitters.empty())) {
        (*audio)["emitters"] = scene.audioEmitters;
    }

    objects.finish(object, std::move(extensions), scene.extras);
    return object;
}

core::Json DocumentWriter::writeLight(const Light& light) {
    core::Json object{{"type", FormatNames::LightTypes::name(light.type)}};
    ObjectWriter::setName(object, light.name);
    ObjectWriter::set(object, "color", ObjectWriter::numbers(light.color), {1.0, 1.0, 1.0});
    ObjectWriter::set(object, "intensity", ObjectWriter::number(light.intensity), 1.0);
    if (light.range) {
        object["range"] = ObjectWriter::number(*light.range);
    }

    if (light.type == Light::Type::Spot) {
        core::Json spot{{"outerConeAngle", ObjectWriter::number(light.spot.outerConeAngle)}};
        ObjectWriter::set(spot, "innerConeAngle", ObjectWriter::number(light.spot.innerConeAngle), 0.0);
        object["spot"] = std::move(spot);
    }

    objects.finish(object, ObjectWriter::copyExtensions(light.extensions), light.extras);
    return object;
}

core::Json DocumentWriter::writeImageLight(const ImageLight& light) {
    core::Json object{{"specularImageSize", light.specularImageSize}, {"specularImages", light.specularImages}};
    ObjectWriter::setName(object, light.name);
    ObjectWriter::set(object, "rotation", ObjectWriter::numbers(light.rotation), {0.0, 0.0, 0.0, 1.0});
    ObjectWriter::set(object, "intensity", ObjectWriter::number(light.intensity), 1.0);
    for (const math::Vec3 coefficient : light.irradianceCoefficients) {
        object["irradianceCoefficients"].push_back(ObjectWriter::numbers(coefficient));
    }

    objects.finish(object, ObjectWriter::copyExtensions(light.extensions), light.extras);
    return object;
}

// A video in a file beside the document stays there, since it streams from the package while it plays, and so does a sound, which may lack the media type that a buffer view needs.
core::Json DocumentWriter::writeVideo(std::size_t index) {
    const Video& video = document.videos[index];
    core::Json object = core::Json::object();
    ObjectWriter::setName(object, video.name);
    ObjectWriter::set(object, "mimeType", video.mimeType, "");
    if (video.storage == Buffer::Storage::File) {
        object["uri"] = video.uri;
    } else {
        object["bufferView"] = video.bufferView ? getView(*video.bufferView) : buffers.add(document.getVideoBytes(index));
    }

    objects.finish(object, ObjectWriter::copyExtensions(video.extensions), video.extras);
    return object;
}

core::Json DocumentWriter::writeLightProfile(std::size_t index) {
    const LightProfile& profile = document.lightProfiles[index];
    core::Json object{{"mimeType", LightProfile::kMimeType}, {"bufferView", profile.bufferView ? getView(*profile.bufferView) : buffers.add(document.getLightProfileBytes(index))}};
    ObjectWriter::setName(object, profile.name);
    objects.finish(object, ObjectWriter::copyExtensions(profile.extensions), profile.extras);
    return object;
}

core::Json DocumentWriter::writeAudioClip(std::size_t index) {
    const AudioClip& clip = document.audioClips[index];
    core::Json object = core::Json::object();
    ObjectWriter::setName(object, clip.name);
    ObjectWriter::set(object, "mimeType", clip.mimeType, "");
    if (clip.storage == Buffer::Storage::File) {
        object["uri"] = clip.uri;
    } else {
        object["bufferView"] = clip.bufferView ? getView(*clip.bufferView) : buffers.add(document.getAudioBytes(index));
    }

    objects.finish(object, ObjectWriter::copyExtensions(clip.extensions), clip.extras);
    return object;
}

core::Json DocumentWriter::writeAudioSource(const AudioSource& source) {
    core::Json object{{"audio", source.clip}};
    ObjectWriter::setName(object, source.name);
    ObjectWriter::set(object, "gain", ObjectWriter::number(source.gain), 1.0);
    ObjectWriter::set(object, "loop", source.loop, false);
    ObjectWriter::set(object, "autoPlay", source.autoPlay, false);
    core::Json extensions = ObjectWriter::copyExtensions(source.extensions);
    const AudioSource::Playback& playback = source.playback;
    if (core::Json* values = ObjectWriter::open(extensions, FormatNames::kAudioGraph, extensions.contains(FormatNames::kAudioGraph) || playback != AudioSource::Playback{})) {
        ObjectWriter::set(*values, "loopStart", ObjectWriter::number(playback.loopStart), 0.0);
        ObjectWriter::set(*values, "loopEnd", ObjectWriter::number(playback.loopEnd), 0.0);
        ObjectWriter::set(*values, "offset", ObjectWriter::number(playback.offset), 0.0);
        ObjectWriter::set(*values, "when", ObjectWriter::number(playback.when), 0.0);
        ObjectWriter::set(*values, "duration", playback.duration ? ObjectWriter::number(*playback.duration) : core::Json(), core::Json());
        ObjectWriter::set(*values, "playbackRate", ObjectWriter::number(playback.playbackRate), 1.0);
        ObjectWriter::set(*values, "priority", playback.priority, 128);
        ObjectWriter::set(*values, "state", playback.state ? core::EnumNames<AudioSource::State>::name(*playback.state) : "", "");
        ObjectWriter::set(*values, "channelInterpretation", core::EnumNames<audio::SoundGraph::ChannelInterpretation>::name(playback.channelInterpretation), core::EnumNames<audio::SoundGraph::ChannelInterpretation>::name(audio::SoundGraph::ChannelInterpretation::Speakers));
    }

    objects.finish(object, std::move(extensions), source.extras);
    return object;
}

core::Json DocumentWriter::writeAudioEmitter(const AudioEmitter& emitter) {
    core::Json object{{"type", emitter.positional ? "positional" : "global"}};
    ObjectWriter::setName(object, emitter.name);
    ObjectWriter::set(object, "gain", ObjectWriter::number(emitter.gain), 1.0);
    ObjectWriter::setIndices(object, "sources", emitter.sources);
    if (emitter.positional) {
        using Model = audio::SpatializerClient::DistanceModel;
        const audio::Emitter::Cone& cone = emitter.positional->cone;
        const audio::Emitter::Falloff& falloff = emitter.positional->falloff;
        core::Json positional = core::Json::object();
        ObjectWriter::set(positional, "coneInnerAngle", ObjectWriter::number(cone.innerAngle), ObjectWriter::number(math::Math::kTau));
        ObjectWriter::set(positional, "coneOuterAngle", ObjectWriter::number(cone.outerAngle), ObjectWriter::number(math::Math::kTau));
        ObjectWriter::set(positional, "coneOuterGain", ObjectWriter::number(cone.outerGain), 0.0);
        ObjectWriter::set(positional, "distanceModel", core::EnumNames<Model>::name(falloff.model), core::EnumNames<Model>::name(Model::Inverse));
        ObjectWriter::set(positional, "maxDistance", std::isfinite(falloff.maxDistance) ? ObjectWriter::number(falloff.maxDistance) : core::Json(0.0), 0.0);
        ObjectWriter::set(positional, "refDistance", ObjectWriter::number(falloff.minDistance), 1.0);
        ObjectWriter::set(positional, "rolloffFactor", ObjectWriter::number(falloff.rolloff), 1.0);
        ObjectWriter::set(object, "positional", std::move(positional), core::Json::object());
    }

    objects.finish(object, ObjectWriter::copyExtensions(emitter.extensions), emitter.extras);
    return object;
}

void DocumentWriter::writeAudio(core::Json& extensions) {
    const bool used = !document.audioClips.empty() || !document.audioSources.empty() || !document.audioEmitters.empty();
    if (core::Json* audio = ObjectWriter::open(extensions, FormatNames::kAudioEmitter, used)) {
        core::Json clips = core::Json::array();
        for (std::size_t index = 0; index < document.audioClips.size(); ++index) {
            clips.push_back(writeAudioClip(index));
        }

        ObjectWriter::set(*audio, "audio", std::move(clips), core::Json::array());
        setList(*audio, "sources", document.audioSources, [this](const AudioSource& source) { return writeAudioSource(source); });
        setList(*audio, "emitters", document.audioEmitters, [this](const AudioEmitter& emitter) { return writeAudioEmitter(emitter); });
    }

    if (core::Json* audio = ObjectWriter::open(extensions, FormatNames::kAudioGraph, !document.audioGraphs.empty())) {
        const core::Json source = audio->contains("graphs") ? (*audio)["graphs"] : core::Json::array();
        core::Json graphs = core::Json::array();
        for (std::size_t index = 0; index < document.audioGraphs.size(); ++index) {
            graphs.push_back(AudioGraphWriter::write(document.audioGraphs[index], index < source.size() ? source[index] : core::Json()));
        }

        (*audio)["graphs"] = std::move(graphs);
    }
}

core::Json DocumentWriter::writeDocumentExtensions() {
    core::Json extensions = ObjectWriter::copyExtensions(document.extensions);
    if (core::Json* lights = ObjectWriter::open(extensions, FormatNames::kLightsPunctual, !document.lights.empty())) {
        setList(*lights, "lights", document.lights, [this](const Light& light) { return writeLight(light); });
    }

    if (core::Json* lights = ObjectWriter::open(extensions, FormatNames::kImageLights, !document.imageLights.empty())) {
        setList(*lights, "lights", document.imageLights, [this](const ImageLight& light) { return writeImageLight(light); });
    }

    if (core::Json* profiles = ObjectWriter::open(extensions, FormatNames::kLightProfiles, !document.lightProfiles.empty())) {
        core::Json list = core::Json::array();
        for (std::size_t index = 0; index < document.lightProfiles.size(); ++index) {
            list.push_back(writeLightProfile(index));
        }

        (*profiles)["lights"] = std::move(list);
    }

    if (core::Json* videos = ObjectWriter::open(extensions, FormatNames::kTextureVideo, !document.videos.empty())) {
        core::Json list = core::Json::array();
        for (std::size_t index = 0; index < document.videos.size(); ++index) {
            list.push_back(writeVideo(index));
        }

        (*videos)["videos"] = std::move(list);
    }

    writeAudio(extensions);
    if (core::Json* variants = ObjectWriter::open(extensions, FormatNames::kMaterialsVariants, !document.variants.empty())) {
        setList(*variants, "variants", document.variants, [](const std::string& name) { return core::Json{{"name", name}}; });
    }

    if (core::Json* interactivity = ObjectWriter::open(extensions, FormatNames::kInteractivity, !document.behaviors.empty())) {
        const core::Json source = interactivity->contains("graphs") ? (*interactivity)["graphs"] : core::Json::array();
        core::Json graphs = core::Json::array();
        for (std::size_t index = 0; index < document.behaviors.size(); ++index) {
            graphs.push_back(BehaviorWriter::write(document.behaviors[index], index < source.size() ? source[index] : core::Json()));
        }

        (*interactivity)["graphs"] = std::move(graphs);
        if (document.behavior != 0 || interactivity->contains("graph")) {
            (*interactivity)["graph"] = document.behavior;
        }
    }

    if (core::Json* packets = ObjectWriter::open(extensions, FormatNames::kXmp, !document.xmpPackets.empty())) {
        (*packets)["packets"] = document.xmpPackets;
    }

    return extensions;
}

// The extensions keep the order of the document, and those that the document did not list follow in alphabetical order.
void DocumentWriter::writeExtensionLists(core::Json& root) const {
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
    ObjectWriter::set(root, "extensionsUsed", join(document.extensionsUsed, carried), core::Json::array());
    ObjectWriter::set(root, "extensionsRequired", join(document.extensionsRequired, needed), core::Json::array());
}

core::Json DocumentWriter::writeAttributes(const std::vector<Mesh::Attribute>& attributes) {
    core::Json object = core::Json::object();
    for (const Mesh::Attribute& attribute : attributes) {
        object[attribute.name] = attribute.accessor;
    }

    return object;
}

void DocumentWriter::setFlag(core::Json& extensions, std::string_view extension, std::string_view key, bool value) {
    if (value && !extensions.contains(extension)) {
        return;
    }

    (*ObjectWriter::open(extensions, extension, true))[key] = value;
}

std::size_t DocumentWriter::getView(std::size_t view) const {
    return buffers.findView(view).value();
}

} // namespace haylen::gltf
