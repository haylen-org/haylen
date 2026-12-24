#include "haylen/debug/TypeInspector.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <utility>

namespace haylen::debug {

void TypeInspector::watch(std::string name, const core::TypeDescriptor& type, void* object, core::Lifetime owner) {
    if (name.empty()) {
        throw std::invalid_argument("A watched object needs a name.");
    }

    if (owner.isEnded()) {
        throw std::invalid_argument(std::format("The owner of the object \"{}\" already ended, so the inspector cannot watch it.", name));
    }

    dropEnded();
    const bool taken = std::ranges::any_of(objects, [&name](const Watched& watched) { return watched.name == name; });
    if (taken) {
        throw std::invalid_argument(std::format("The inspector already watches an object named \"{}\". Give each watched object a name of its own.", name));
    }

    const auto place = std::ranges::lower_bound(objects, name, {}, &Watched::name);
    objects.insert(place, {.name = std::move(name), .type = &type, .object = object, .owner = std::move(owner)});
}

void TypeInspector::unwatch(std::string_view name) noexcept {
    std::erase_if(objects, [name](const Watched& watched) { return watched.name == name; });
}

core::Connection TypeInspector::addRoot(std::string name, std::shared_ptr<Inspector::Root> root, core::Lifetime owner) {
    if (name.empty() || name == kRoot || name.find('.') != std::string::npos) {
        throw std::invalid_argument(std::format("The inspector cannot add a root named \"{}\". Name a root with one key that is not \"{}\", such as \"csharp\".", name, kRoot));
    }

    if (owner.isEnded()) {
        throw std::invalid_argument(std::format("The owner of the root \"{}\" already ended, so the inspector cannot add it.", name));
    }

    dropEnded();
    if (findRoot(name) != nullptr) {
        throw std::invalid_argument(std::format("The inspector already has a root named \"{}\" of a plugin. Give each root a name of its own.", name));
    }

    auto entry = std::make_shared<RootEntry>();
    entry->inspector = this;
    entry->name = std::move(name);
    entry->root = std::move(root);
    entry->owner = std::move(owner);
    roots.push_back(entry);
    return core::Connection(std::weak_ptr<core::Connection::Link>(entry));
}

void TypeInspector::RootEntry::disconnect() {
    if (inspector != nullptr) {
        std::erase_if(inspector->roots, [this](const std::shared_ptr<RootEntry>& entry) { return entry.get() == this; });
        inspector = nullptr;
    }
}

// The listing fills its storage before, so listing the same objects again allocates nothing.
void TypeInspector::list(std::span<const std::string> path, Inspector::Listing& listing) {
    dropEnded();
    if (path.empty()) {
        listRoots(path, listing);
        return;
    }

    if (const std::shared_ptr<Inspector::Root> root = findRoot(path.front())) {
        root->list(path.subspan(1), listing);
        return;
    }

    if (path.front() != kRoot) {
        requireScripts(path).list(path, listing);
        return;
    }

    if (path.size() == 1) {
        listObjects(listing);
        return;
    }

    const Watched& watched = at(path[1]);
    if (path.size() > 2) {
        throw std::invalid_argument(std::format("The value at \"{}\" holds nothing to list.", Inspector::joinPath(path)));
    }

    listProperties(watched, listing);
}

void TypeInspector::set(std::span<const std::string> path, std::string_view text) {
    dropEnded();
    if (const std::shared_ptr<Inspector::Root> root = path.empty() ? nullptr : findRoot(path.front())) {
        root->set(path.subspan(1), text);
        return;
    }

    if (!path.empty() && path.front() != kRoot) {
        requireScripts(path).set(path, text);
        return;
    }

    if (path.size() != 3) {
        throw std::invalid_argument(std::format("The inspector sets only a property of a watched object, such as \"{}.player.speed\".", kRoot));
    }

    Watched& watched = at(path[1]);
    const core::TypeDescriptor::Property& property = PropertyInspector::find(*watched.type, path[2]);
    watched.type->write(watched.object, property, PropertyInspector::read(property, text));
}

// Native objects have no pick tags, which only the draws of scripts carry, so the selection stays with the scripts.
bool TypeInspector::select(const Picking::Tag& tag) {
    return scripts != nullptr && scripts->select(tag);
}

void TypeInspector::clearSelection() {
    if (scripts != nullptr) {
        scripts->clearSelection();
    }
}

void TypeInspector::highlight(std::span<const std::string> path) {
    dropEnded();
    const std::shared_ptr<Inspector::Root> shown = path.empty() ? nullptr : findRoot(path.front());
    for (std::size_t index = 0; index < roots.size(); ++index) {
        const std::shared_ptr<Inspector::Root> root = roots[index]->root;
        root->highlight(root == shown ? path.subspan(1) : std::span<const std::string>());
    }
}

void TypeInspector::dropEnded() noexcept {
    std::erase_if(objects, [](const Watched& watched) { return watched.owner.isEnded(); });
    // clang-format off
    std::erase_if(roots, [](const std::shared_ptr<RootEntry>& entry) {
        if (!entry->owner.isEnded()) {
            return false;
        }

        entry->inspector = nullptr;
        return true;
    });
    // clang-format on
}

std::shared_ptr<Inspector::Root> TypeInspector::findRoot(std::string_view name) const {
    const auto found = std::ranges::find_if(roots, [name](const std::shared_ptr<RootEntry>& entry) { return !entry->blocked && entry->name == name; });
    return found == roots.end() ? nullptr : (*found)->root;
}

TypeInspector::Watched& TypeInspector::at(std::string_view name) {
    const auto found = std::ranges::find(objects, name, &Watched::name);
    if (found == objects.end()) {
        throw std::invalid_argument(std::format("The inspector watches no object named \"{}\".", name));
    }

    return *found;
}

Inspector::Provider& TypeInspector::requireScripts(std::span<const std::string> path) const {
    if (scripts == nullptr) {
        throw std::invalid_argument(std::format("The inspector has no root \"{}\". The console command \"inspect\" lists its roots.", path.front()));
    }

    return *scripts;
}

// The roots of the scripts come first in their own order, the roots of plugins follow them in the order they were added, and the root of the watched objects comes last.
void TypeInspector::listRoots(std::span<const std::string> path, Inspector::Listing& listing) {
    if (scripts != nullptr) {
        scripts->list(path, listing);
    } else {
        listing.entries.clear();
    }

    listAddedRoots(listing);
    Inspector::Entry& root = listing.entries.emplace_back();
    root.key = kRoot;
    root.type = kRoot;
    root.editable = false;
    root.expandable = true;
    root.value.clear();
    if (objects.empty()) {
        root.value = "Empty";
    } else {
        Inspector::appendCount(root.value, objects.size(), "object", "objects");
    }
}

// A root of a plugin takes the place of the root of the scripts with its name.
void TypeInspector::listAddedRoots(Inspector::Listing& listing) const {
    std::erase_if(listing.entries, [this](const Inspector::Entry& entry) { return findRoot(entry.key) != nullptr; });
    for (std::size_t index = 0; index < roots.size(); ++index) {
        const std::shared_ptr<RootEntry> added = roots[index];
        if (added->blocked) {
            continue;
        }

        Inspector::Entry& entry = listing.entries.emplace_back();
        entry.key = added->name;
        entry.type = added->name;
        entry.editable = false;
        entry.expandable = true;
        entry.metadata.clear();
        entry.value.clear();
        added->root->summarize(entry.value);
    }
}

void TypeInspector::listObjects(Inspector::Listing& listing) const {
    Inspector::Writer entries(listing);
    for (const Watched& watched : objects) {
        if (entries.isFull()) {
            return;
        }

        entries.add(watched.name, watched.type->getName(), true);
    }
}

void TypeInspector::listProperties(const Watched& watched, Inspector::Listing& listing) {
    if (!watched.type->isValid(watched.object)) {
        throw std::invalid_argument(std::format("The object \"{}\" is no longer usable, so the inspector lists nothing of it.", watched.name));
    }

    Inspector::Writer entries(listing);
    properties.list(*watched.type, [&watched](const core::TypeDescriptor::Property& property) { return watched.type->read(watched.object, property); }, entries);
}

} // namespace haylen::debug
