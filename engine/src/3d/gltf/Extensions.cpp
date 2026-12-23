#include "haylen/3d/gltf/Extensions.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/3d/gltf/Reader.hpp"

namespace haylen::gltf {

Extensions::~Extensions() {
    for (const std::shared_ptr<Entry>& entry : entries) {
        entry->extensions = nullptr;
    }
}

void Extensions::Entry::disconnect() {
    if (extensions == nullptr) {
        return;
    }

    std::erase_if(extensions->entries, [this](const std::shared_ptr<Entry>& entry) { return entry.get() == this; });
    extensions->names.reset();
    extensions = nullptr;
}

void Extensions::Entry::setBlocked(bool value) {
    blocked = value;
    if (extensions != nullptr) {
        extensions->names.reset();
    }
}

core::Connection Extensions::add(std::string name, core::Lifetime owner) {
    if (name.empty()) {
        throw std::invalid_argument("A glTF extension needs a name, such as \"EXT_lights_area\".");
    }

    if (name == "EXT_texture_avif") {
        throw std::invalid_argument("The glTF extension \"EXT_texture_avif\" holds images in the AVIF format, which Haylen does not read. Export the textures of the model as PNG, JPEG or WebP images.");
    }

    if (std::ranges::find(Reader::kSupportedExtensions, name) != Reader::kSupportedExtensions.end()) {
        throw std::invalid_argument(std::format("Haylen already reads the glTF extension \"{}\", so it needs no adding.", name));
    }

    removeEnded();
    if (isTaken(name)) {
        throw std::invalid_argument(std::format("The glTF extension \"{}\" is already added. Disconnect it before adding it again.", name));
    }

    auto entry = std::make_shared<Entry>();
    entry->extensions = this;
    entry->name = std::move(name);
    entry->owner = std::move(owner);
    const auto position = std::ranges::upper_bound(entries, entry->name, {}, [](const std::shared_ptr<Entry>& item) -> const std::string& { return item->name; });
    entries.insert(position, entry);
    names.reset();
    return core::Connection(std::weak_ptr<core::Connection::Link>(entry));
}

std::shared_ptr<const std::vector<std::string>> Extensions::getNames() {
    removeEnded();
    if (names) {
        return names;
    }

    auto made = std::make_shared<std::vector<std::string>>();
    for (const std::shared_ptr<Entry>& entry : entries) {
        if (!entry->blocked && (made->empty() || made->back() != entry->name)) {
            made->push_back(entry->name);
        }
    }

    names = std::move(made);
    return names;
}

void Extensions::removeEnded() {
    // clang-format off
    const std::size_t removed = std::erase_if(entries, [](const std::shared_ptr<Entry>& entry) {
        if (!entry->owner.isEnded()) {
            return false;
        }

        entry->extensions = nullptr;
        return true;
    });
    // clang-format on
    if (removed > 0) {
        names.reset();
    }
}

bool Extensions::isTaken(std::string_view name) const {
    return std::ranges::any_of(entries, [name](const std::shared_ptr<Entry>& entry) { return entry->name == name && !entry->owner.isRetiring(); });
}

} // namespace haylen::gltf
