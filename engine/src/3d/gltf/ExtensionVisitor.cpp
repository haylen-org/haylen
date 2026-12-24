#include "3d/gltf/ExtensionVisitor.hpp"

#include <exception>
#include <format>
#include <optional>
#include <utility>

#include "3d/gltf/FormatNames.hpp"
#include "haylen/3d/gltf/ExtensionReader.hpp"
#include "haylen/3d/gltf/ReadError.hpp"
#include "haylen/core/ExceptionText.hpp"

namespace haylen::gltf {

ExtensionVisitor::ExtensionVisitor(Document& value, const Limits& limits, const ExtensionSet& extensions, const Diagnostics& documentDiagnostics) : document(value), diagnostics(documentDiagnostics), target(value, limits) {
    for (const std::string& name : document.extensionsUsed) {
        const ExtensionSet::Entry* entry = extensions.find(name);
        if (entry != nullptr && entry->reader != nullptr) {
            readers.push_back(entry);
        }
    }
}

void ExtensionVisitor::visit(Document& document, const Limits& limits, const ExtensionSet& extensions, const Diagnostics& diagnostics) {
    ExtensionVisitor(document, limits, extensions, diagnostics).visitDocument();
}

void ExtensionVisitor::visitDocument() {
    const std::string audio = std::format("/extensions/{}/", FormatNames::kAudioEmitter);
    read([this]() -> core::Json& { return document.extensions; }, {});
    visitAccessors();
    visitAnimations();
    visitList(document.audioClips, audio + "audio/");
    visitList(document.audioEmitters, audio + "emitters/");
    visitList(document.audioSources, audio + "sources/");
    visitList(document.buffers, "/buffers/");
    visitList(document.bufferViews, "/bufferViews/");
    visitList(document.cameras, "/cameras/");
    visitList(document.images, "/images/");
    visitList(document.imageLights, std::format("/extensions/{}/lights/", FormatNames::kImageLights));
    visitList(document.lightProfiles, std::format("/extensions/{}/lights/", FormatNames::kLightProfiles));
    visitList(document.lights, std::format("/extensions/{}/lights/", FormatNames::kLightsPunctual));
    visitMaterials();
    visitMeshes();
    visitList(document.nodes, "/nodes/");
    visitList(document.samplers, "/samplers/");
    visitList(document.scenes, "/scenes/");
    visitList(document.skins, "/skins/");
    visitList(document.textures, "/textures/");
    visitList(document.videos, std::format("/extensions/{}/videos/", FormatNames::kTextureVideo));
}

void ExtensionVisitor::visitAccessors() {
    for (std::size_t index = 0; index < document.accessors.size(); ++index) {
        Accessor& accessor = document.accessors[index];
        const std::string pointer = std::format("/accessors/{}", index);
        read([&accessor]() -> core::Json& { return accessor.extensions; }, pointer);
        if (accessor.sparse) {
            read([&accessor]() -> core::Json& { return accessor.sparse->extensions; }, pointer + "/sparse");
        }
    }
}

void ExtensionVisitor::visitAnimations() {
    for (std::size_t index = 0; index < document.animations.size(); ++index) {
        Animation& animation = document.animations[index];
        const std::string pointer = std::format("/animations/{}", index);
        read([&animation]() -> core::Json& { return animation.extensions; }, pointer);
        visitList(animation.samplers, pointer + "/samplers/");
        for (std::size_t channel = 0; channel < animation.channels.size(); ++channel) {
            Animation::Channel& entry = animation.channels[channel];
            const std::string channelPointer = std::format("{}/channels/{}", pointer, channel);
            read([&entry]() -> core::Json& { return entry.extensions; }, channelPointer);
            read([&entry]() -> core::Json& { return entry.targetExtensions; }, channelPointer + "/target");
        }
    }
}

void ExtensionVisitor::visitMaterials() {
    for (std::size_t index = 0; index < document.materials.size(); ++index) {
        Material& material = document.materials[index];
        const std::string pointer = std::format("/materials/{}", index);
        const std::string pbr = pointer + "/pbrMetallicRoughness";
        read([&material]() -> core::Json& { return material.extensions; }, pointer);
        read([&material]() -> core::Json& { return material.pbrExtensions; }, pbr);
        visitTexture(material.baseColorTexture, pbr + "/baseColorTexture");
        visitTexture(material.metallicRoughnessTexture, pbr + "/metallicRoughnessTexture");
        visitTexture(material.normalTexture, pointer + "/normalTexture");
        visitTexture(material.occlusionTexture, pointer + "/occlusionTexture");
        visitTexture(material.emissiveTexture, pointer + "/emissiveTexture");
    }
}

void ExtensionVisitor::visitTexture(std::optional<Material::TextureInfo>& texture, const std::string& pointer) {
    if (texture) {
        read([&texture]() -> core::Json& { return texture->extensions; }, pointer);
    }
}

void ExtensionVisitor::visitMeshes() {
    for (std::size_t index = 0; index < document.meshes.size(); ++index) {
        Mesh& mesh = document.meshes[index];
        const std::string pointer = std::format("/meshes/{}", index);
        read([&mesh]() -> core::Json& { return mesh.extensions; }, pointer);
        visitList(mesh.primitives, pointer + "/primitives/");
    }
}

template <typename Item> void ExtensionVisitor::visitList(std::vector<Item>& items, std::string_view prefix) {
    const std::size_t count = items.size();
    for (std::size_t index = 0; index < count; ++index) {
        read([&items, index]() -> core::Json& { return items[index].extensions; }, std::format("{}{}", prefix, index));
    }
}

template <typename Find> void ExtensionVisitor::read(Find&& find, const std::string& pointer) {
    if (!find().is_object()) {
        return;
    }

    for (const ExtensionSet::Entry* entry : readers) {
        const core::Json& held = find();
        const auto found = held.find(entry->name);
        if (found == held.end()) {
            continue;
        }

        const core::Json data = *found;
        std::optional<core::Json> value;
        try {
            value = entry->reader->read({.extension = entry->name, .pointer = pointer, .data = data}, target);
        } catch (const ReadError&) {
            throw;
        } catch (const std::exception& failure) {
            const std::string place = pointer.empty() ? std::string("the document") : std::format("\"{}\"", pointer);
            diagnostics.refuse(ReadError::Problem::ExtensionData, std::format("holds data of the extension \"{}\" at {} that the reader of the extension refused", entry->name, place), core::ExceptionText::describe(failure));
        }

        if (value) {
            find()[entry->name] = std::move(*value);
        }
    }
}

} // namespace haylen::gltf
