#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/platform/GamepadLabels.hpp"

namespace haylen::input {

// The mappings that tell how gamepads label their face buttons from the USB ids of their maker and product, which plugins and the app add for gamepads whose system reports no layout of their buttons or reports a wrong one. A gamepad that a mapping names takes its labels from the mapping added last that names it, before the labels that its system reports, while a system that reports no USB ids keeps its own labels.
class GamepadMappings final {
  public:
    // How the gamepads of a maker, or of one product of it when `product` is not 0, label their face buttons.
    struct Mapping {
        std::uint32_t vendor = 0;
        std::uint32_t product = 0;
        platform::GamepadLabels labels = platform::GamepadLabels::Unknown;
    };

    static constexpr std::uint32_t kMaxId = 0xFFFF;

    // Adds a mapping before the others, until the owner ends or the connection is disconnected. Throws `std::invalid_argument` for a vendor outside 1 to 0xFFFF or a product above 0xFFFF.
    core::Connection add(const Mapping& mapping, core::Lifetime owner);

    // The labels of the mapping added last that names a gamepad, or none.
    [[nodiscard]] std::optional<platform::GamepadLabels> find(std::uint16_t vendor, std::uint16_t product) const noexcept;

    void clear() noexcept {
        entries.clear();
    }

  private:
    struct Entry final : core::Connection::Link {
        Mapping mapping;
        core::Lifetime owner;
        bool connected = true;
        bool blocked = false;

        void disconnect() override {
            connected = false;
        }
        [[nodiscard]] bool isConnected() const noexcept override {
            return connected && !owner.isEnded();
        }
        void setBlocked(bool value) override {
            blocked = value;
        }
        [[nodiscard]] bool isBlocked() const noexcept override {
            return blocked;
        }
    };

    std::vector<std::shared_ptr<Entry>> entries;
};

} // namespace haylen::input
