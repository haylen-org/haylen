#include "haylen/3d/nodes/BehaviorOperations3D.hpp"

#include <format>
#include <stdexcept>
#include <utility>
#include <vector>

#include "3d/nodes/BehaviorEvents3D.hpp"
#include "3d/nodes/BehaviorFlows3D.hpp"
#include "3d/nodes/BehaviorMath3D.hpp"
#include "3d/nodes/BehaviorObjects3D.hpp"
#include "3d/nodes/BehaviorVectors3D.hpp"

namespace haylen::nodes3d {

BehaviorOperations3D::BehaviorOperations3D() {
    BehaviorMath3D::addTo(*this);
    BehaviorVectors3D::addTo(*this);
    BehaviorFlows3D::addTo(*this);
    BehaviorObjects3D::addTo(*this);
    BehaviorEvents3D::addTo(*this);
}

BehaviorOperations3D::~BehaviorOperations3D() {
    for (const auto& [key, entry] : entries) {
        entry->operations = nullptr;
    }
}

void BehaviorOperations3D::Entry::disconnect() {
    if (operations == nullptr) {
        return;
    }

    BehaviorOperations3D& registry = *std::exchange(operations, nullptr);
    registry.entries.erase(registry.entries.find(key));
    ++registry.version;
}

core::Connection BehaviorOperations3D::add(std::string_view extension, std::string_view name, Factory factory, core::Lifetime owner) {
    if (extension.empty()) {
        throw std::invalid_argument(std::format("The behavior operation \"{}\" needs the name of the glTF extension that defines it.", name));
    }

    const std::size_t slash = name.find('/');
    if (slash == std::string_view::npos || slash == 0 || slash + 1 == name.size()) {
        throw std::invalid_argument(std::format("The behavior operation \"{}\" needs a name with its domain and a slash, such as \"spawner/spawn\".", name));
    }

    const std::string key = getKey(extension, name);
    const auto position = entries.find(key);
    if (position != entries.end() && position->second->isConnected()) {
        throw std::invalid_argument(std::format("The behavior operation \"{}\" of the extension \"{}\" is already added. Disconnect it before adding it again.", name, extension));
    }

    auto entry = std::make_shared<Entry>();
    entry->operations = this;
    entry->key = key;
    entry->factory = std::move(factory);
    entry->owner = std::move(owner);
    if (position != entries.end()) {
        position->second->operations = nullptr;
    }

    entries.insert_or_assign(key, entry);
    ++version;
    return core::Connection(std::weak_ptr<core::Connection::Link>(entry));
}

// The operations leave the registry before their factories go, since what a factory holds may end other registrations as it goes.
void BehaviorOperations3D::removeAdded() {
    std::vector<std::shared_ptr<Entry>> removed;
    for (auto position = entries.begin(); position != entries.end();) {
        if (position->second->builtIn) {
            ++position;
            continue;
        }

        position->second->operations = nullptr;
        removed.push_back(std::move(position->second));
        position = entries.erase(position);
    }

    version += removed.empty() ? 0 : 1;
}

const BehaviorOperations3D::Factory* BehaviorOperations3D::find(std::string_view extension, std::string_view name) const {
    const auto position = entries.find(getKey(extension, name));
    if (position == entries.end() || !position->second->isConnected() || position->second->blocked) {
        return nullptr;
    }

    return &position->second->factory;
}

void BehaviorOperations3D::addBuiltIn(std::string_view extension, std::string_view name, Factory factory) {
    auto entry = std::make_shared<Entry>();
    entry->operations = this;
    entry->key = getKey(extension, name);
    entry->factory = std::move(factory);
    entry->builtIn = true;
    entries.insert_or_assign(entry->key, entry);
}

std::string BehaviorOperations3D::getKey(std::string_view extension, std::string_view name) {
    return std::format("{}:{}", extension, name);
}

} // namespace haylen::nodes3d
