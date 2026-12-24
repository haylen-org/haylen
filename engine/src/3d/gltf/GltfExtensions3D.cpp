#include "haylen/3d/gltf/GltfExtensions3D.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/3d/gltf/GltfReader3D.hpp"

namespace haylen::gltf {

void GltfExtensions3D::Entry::disconnect() {
    if (const std::shared_ptr<State> held = state.lock()) {
        const std::scoped_lock lock(held->mutex);
        std::erase_if(held->entries, [this](const std::shared_ptr<Entry>& entry) { return entry.get() == this; });
        held->set.reset();
    }

    state.reset();
}

void GltfExtensions3D::Entry::setBlocked(bool value) {
    const std::shared_ptr<State> held = state.lock();
    if (held == nullptr) {
        blocked = value;
        return;
    }

    const std::scoped_lock lock(held->mutex);
    blocked = value;
    held->set.reset();
}

core::Connection GltfExtensions3D::add(std::string name, core::Lifetime owner, std::shared_ptr<const ExtensionReader3D> reader, bool readsLater) {
    if (name.empty()) {
        throw std::invalid_argument("A glTF extension needs a name, such as \"EXT_lights_area\".");
    }

    if (name == "EXT_texture_avif") {
        throw std::invalid_argument("The glTF extension \"EXT_texture_avif\" holds images in the AVIF format, which Haylen does not read. Export the textures of the model as PNG, JPEG or WebP images.");
    }

    if (std::ranges::find(GltfReader3D::kSupportedExtensions, name) != GltfReader3D::kSupportedExtensions.end()) {
        throw std::invalid_argument(std::format("Haylen already reads the glTF extension \"{}\", so it needs no adding.", name));
    }

    auto entry = std::make_shared<Entry>();
    entry->state = state;
    entry->name = std::move(name);
    entry->owner = std::move(owner);
    entry->reader = std::move(reader);
    entry->readsLater = readsLater;

    const std::scoped_lock lock(state->mutex);
    removeEnded(*state);
    std::vector<std::shared_ptr<Entry>>& entries = state->entries;
    if (std::ranges::any_of(entries, [&entry](const std::shared_ptr<Entry>& held) { return held->name == entry->name && !held->owner.isRetiring(); })) {
        throw std::invalid_argument(std::format("The glTF extension \"{}\" is already added. Disconnect it before adding it again.", entry->name));
    }

    const auto position = std::ranges::upper_bound(entries, entry->name, {}, [](const std::shared_ptr<Entry>& item) -> const std::string& { return item->name; });
    entries.insert(position, entry);
    state->set.reset();
    return core::Connection(std::weak_ptr<core::Connection::Link>(entry));
}

std::shared_ptr<const ExtensionSet3D> GltfExtensions3D::getSet() const {
    const std::scoped_lock lock(state->mutex);
    removeEnded(*state);
    if (state->set) {
        return state->set;
    }

    std::vector<ExtensionSet3D::Entry> added;
    for (const std::shared_ptr<Entry>& entry : state->entries) {
        if (!entry->blocked && (added.empty() || added.back().name != entry->name)) {
            added.push_back({.name = entry->name, .reader = entry->reader, .readsLater = entry->readsLater});
        }
    }

    state->set = std::make_shared<const ExtensionSet3D>(std::move(added));
    return state->set;
}

void GltfExtensions3D::removeEnded(State& state) {
    if (std::erase_if(state.entries, [](const std::shared_ptr<Entry>& entry) { return entry->owner.isEnded(); }) > 0) {
        state.set.reset();
    }
}

} // namespace haylen::gltf
