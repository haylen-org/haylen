#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"

namespace haylen::gltf {

// The extensions of glTF that the code of an app reads itself, besides those that the reader knows. A file that requires one of them reads instead of failing, and its document keeps the extension as its JSON for the app. Each name leaves with its connection or with its owner.
class Extensions final {
  public:
    Extensions() = default;
    ~Extensions();

    Extensions(const Extensions&) = delete;
    Extensions& operator=(const Extensions&) = delete;

    // Throws `std::invalid_argument` for an empty name, a name that the reader knows, an extension whose data Haylen cannot read, such as the AVIF images of `EXT_texture_avif`, and a name that is already added.
    core::Connection add(std::string name, core::Lifetime owner = {});

    // The names that are added and not blocked, in the order of their names. The list stays the same until a name comes or goes, so work on another thread reads it without a copy.
    [[nodiscard]] std::shared_ptr<const std::vector<std::string>> getNames();

  private:
    struct Entry final : core::Connection::Link {
        Extensions* extensions = nullptr;
        std::string name;
        core::Lifetime owner;
        bool blocked = false;

        void disconnect() override;
        [[nodiscard]] bool isConnected() const noexcept override {
            return extensions != nullptr && !owner.isEnded();
        }
        void setBlocked(bool value) override;
        [[nodiscard]] bool isBlocked() const noexcept override {
            return blocked;
        }
    };

    void removeEnded();
    [[nodiscard]] bool isTaken(std::string_view name) const;

    std::vector<std::shared_ptr<Entry>> entries;
    std::shared_ptr<const std::vector<std::string>> names;
};

} // namespace haylen::gltf
