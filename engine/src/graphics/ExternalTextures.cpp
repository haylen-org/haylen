#include "haylen/graphics/ExternalTextures.hpp"

#include <algorithm>
#include <exception>
#include <utility>

#include "haylen/graphics/ExternalTexture.hpp"

namespace haylen::graphics {

ExternalTextures::~ExternalTextures() {
    clear();
}

void ExternalTextures::Entry::disconnect() {
    if (textures != nullptr) {
        std::erase_if(textures->entries, [this](const std::shared_ptr<Entry>& entry) { return entry.get() == this; });
        textures = nullptr;
    }
}

core::Connection ExternalTextures::add(std::shared_ptr<ExternalTexture> texture, core::Lifetime owner) {
    auto entry = std::make_shared<Entry>();
    entry->textures = this;
    entry->texture = std::move(texture);
    entry->owner = std::move(owner);
    entries.push_back(entry);
    return core::Connection(std::weak_ptr<core::Connection::Link>(entry));
}

bool ExternalTextures::hasNewFrame() const {
    return std::ranges::any_of(entries, [](const std::shared_ptr<Entry>& entry) { return entry->isConnected() && !entry->blocked && entry->texture->hasNewFrame(); });
}

// The entries whose owner ended leave first, and the walk goes over a copy, which keeps its capacity for the next frame, so a listener may add or remove textures. A texture that fails, such as one with a buffer that the device does not import, keeps no other from updating, and the first failure leaves once the walk ends, since the engine reports only the first error of an app.
void ExternalTextures::update(Device& device) {
    // clang-format off
    std::erase_if(entries, [](const std::shared_ptr<Entry>& entry) {
        if (!entry->owner.isEnded()) {
            return false;
        }

        entry->textures = nullptr;
        return true;
    });
    // clang-format on

    updating.assign(entries.begin(), entries.end());
    std::exception_ptr failure;
    for (const std::shared_ptr<Entry>& entry : updating) {
        if (!entry->isConnected() || entry->blocked) {
            continue;
        }

        try {
            entry->texture->update(device);
        } catch (const std::exception&) {
            failure = failure != nullptr ? failure : std::current_exception();
        }
    }

    updating.clear();
    if (failure != nullptr) {
        std::rethrow_exception(failure);
    }
}

void ExternalTextures::refill(Device& device) {
    for (const std::shared_ptr<Entry>& entry : entries) {
        entry->texture->refill(device);
    }
}

void ExternalTextures::clear() {
    for (const std::shared_ptr<Entry>& entry : std::exchange(entries, {})) {
        entry->textures = nullptr;
        entry->texture->detach();
    }
}

} // namespace haylen::graphics
