#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/core/Owners.hpp"
#include "haylen/platform/NativeRepliesProvider.hpp"
#include "platform/BridgeRelay.hpp"
#include "platform/NativeEvents.hpp"
#include "platform/ScreenRelay.hpp"

namespace haylen::platform {

// Provides `haylen.platform.NativeReplies`, which carries what the native parts of plugins in any language answer to the bridge and the screens of the engine, such as those of a port, while the native parts of the platforms of the engine hand their answers to the relays directly. The process keeps the one instance with the relays of the bridge and of the screens.
class NativeRepliesService final : public NativeRepliesProvider {
  public:
    explicit NativeRepliesService(core::Owners known) noexcept : owners(known) {}

    void resolve(const NativeRepliesClient::Reply& reply) override;
    void emit(const NativeRepliesClient::Event& event) override;
    void finishScreen(const NativeRepliesClient::Reply& reply) override;
    void restoreScreen(const NativeRepliesClient::Restored& restored) override;
    [[nodiscard]] HaylenHandle listen(std::string_view event, HaylenOwner owner) override;
    void removeListener(HaylenHandle listener) override;

    [[nodiscard]] BridgeRelay& getBridgeRelay() noexcept {
        return bridgeRelay;
    }

    [[nodiscard]] ScreenRelay& getScreenRelay() noexcept {
        return screenRelay;
    }

    [[nodiscard]] NativeEvents& getNativeEvents() noexcept {
        return nativeEvents;
    }

  private:
    core::Owners owners;
    BridgeRelay bridgeRelay;
    ScreenRelay screenRelay;
    NativeEvents nativeEvents;
};

} // namespace haylen::platform
