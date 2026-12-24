#pragma once

#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "core/OwnedEntries.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/platform/Bridge.hpp"
#include "haylen/platform/BridgeProvider.hpp"

namespace haylen::core {
class LifetimesService;
}

namespace haylen::platform {

class Screens;

// The provider of `haylen.platform.Bridge`, which the platform plugin owns: it calls the methods of plugins, opens their screens and hears their events through the bridge of the app, and lets every callback go once its call ended, its owner ended or the app stopped.
class BridgeService final : public BridgeProvider {
  public:
    BridgeService();

    void start(Bridge& channel, Screens& pluginScreens, core::LifetimesService& owners);
    void stop() noexcept;

    [[nodiscard]] HaylenHandle call(const BridgeClient::Call& call, HaylenCallback answer) override;
    [[nodiscard]] HaylenHandle openScreen(const BridgeClient::Screen& screen, HaylenCallback answer) override;
    void cancel(HaylenHandle call) override;
    [[nodiscard]] HaylenHandle listen(std::string_view event, HaylenCallback listener, HaylenOwner owner) override;
    void removeListener(HaylenHandle listener) override;

  private:
    using Timeout = std::optional<std::chrono::steady_clock::duration>;

    // A call or a screen that waits for its end, whose number the bridge and the screens each count on their own.
    struct Pending {
        core::ContractCallback answer;
        std::uint64_t number = 0;
        bool screen = false;
        bool settled = false;
    };

    struct Listener {
        core::ContractCallback callback;
        core::Connection connection;
    };

    [[nodiscard]] static core::Json parse(std::string_view text, std::string_view subject);
    [[nodiscard]] static Timeout readTimeout(double seconds);
    [[nodiscard]] static std::string describe(const Bridge::Error& error);
    static void send(const core::ContractCallback& answer, const Bridge::Result& result);

    // Adds an entry for the callback under the owner and starts the call with it, and takes the entry out again when the start throws.
    template <typename Start> [[nodiscard]] HaylenHandle begin(bool screen, HaylenCallback answer, HaylenOwner owner, const Start& start);
    void settle(HaylenHandle handle, const Bridge::Result& result);
    void giveUp(const Pending& pending);
    [[nodiscard]] core::LifetimesService& requireOwners() const;

    Bridge* bridge = nullptr;
    Screens* screens = nullptr;
    core::LifetimesService* lifetimes = nullptr;
    core::OwnedEntries<std::shared_ptr<Pending>> calls;
    core::OwnedEntries<std::shared_ptr<Listener>> listeners;
    core::LifetimeSource alive;
};

} // namespace haylen::platform
