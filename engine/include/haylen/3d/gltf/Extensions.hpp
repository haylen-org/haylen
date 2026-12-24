#pragma once

#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "haylen/3d/gltf/ExtensionReader.hpp"
#include "haylen/3d/gltf/ExtensionSet.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"

namespace haylen::gltf {

// The extensions of glTF that the code of an app reads itself, besides those that the reader knows. A file that requires one of them reads instead of failing, its document keeps the data of the extension as its JSON, and an extension with a reader turns that data into what the document holds. Each one leaves with its connection or with its owner.
class Extensions final {
  public:
    Extensions() = default;

    Extensions(const Extensions&) = delete;
    Extensions& operator=(const Extensions&) = delete;

    // Throws `std::invalid_argument` for an empty name, a name that the reader knows, an extension whose data Haylen cannot read, such as the AVIF images of `EXT_texture_avif`, and a name that is already added. The value `readsLater` is the one of `ExtensionSet::Entry`.
    core::Connection add(std::string name, core::Lifetime owner = {}, std::shared_ptr<const ExtensionReader> reader = {}, bool readsLater = false);

    // The extensions that are added and not blocked, which every read of a file takes. The set stays the same until an extension comes or goes, so every read shares it, and the frame thread and the workers may ask for it.
    [[nodiscard]] std::shared_ptr<const ExtensionSet> getSet() const;

  private:
    struct Entry;

    // What the frame thread changes while workers ask for the set, which the connections hold weakly, since one may outlive the extensions.
    struct State {
        std::mutex mutex;
        std::vector<std::shared_ptr<Entry>> entries;
        std::shared_ptr<const ExtensionSet> set;
    };

    struct Entry final : core::Connection::Link {
        std::weak_ptr<State> state;
        std::string name;
        std::shared_ptr<const ExtensionReader> reader;
        core::Lifetime owner;
        bool readsLater = false;
        bool blocked = false;

        void disconnect() override;
        [[nodiscard]] bool isConnected() const noexcept override {
            return !state.expired() && !owner.isEnded();
        }
        void setBlocked(bool value) override;
        [[nodiscard]] bool isBlocked() const noexcept override {
            return blocked;
        }
    };

    static void removeEnded(State& state);

    std::shared_ptr<State> state = std::make_shared<State>();
};

} // namespace haylen::gltf
