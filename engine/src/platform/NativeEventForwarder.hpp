#pragma once

#include <map>
#include <set>
#include <string>
#include <string_view>

#include "haylen/core/EventBus.hpp"
#include "haylen/core/FrameQueue.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/platform/NativeCallsClient.hpp"
#include "platform/NativeEvents.hpp"

namespace haylen::platform {

// Hands the events of an engine that native listeners hear to the platform through `deliver` of `haylen.platform.NativeCalls`, each with its registered fields as a JSON object, and follows the listeners that come and go while the app runs. A name that no event of the engine takes once the app started, after its plugins registered their events, is logged once.
class NativeEventForwarder final {
  public:
    NativeEventForwarder(NativeEvents& source, core::EventBus& eventBus, const core::TypeRegistry& registry, core::FrameQueue& frameQueue, NativeCallsClient nativeCalls);
    ~NativeEventForwarder();

    NativeEventForwarder(const NativeEventForwarder&) = delete;
    NativeEventForwarder& operator=(const NativeEventForwarder&) = delete;

  private:
    void follow();
    void deliver(const std::string& name, const core::EventBus::Event& event) const;
    [[nodiscard]] core::Json encodeFields(const core::TypeDescriptor& type, const void* object) const;
    [[nodiscard]] core::Json encode(const core::Variant& value) const;

    NativeEvents& names;
    core::EventBus& bus;
    const core::TypeRegistry& types;
    core::FrameQueue& queue;
    NativeCallsClient calls;
    core::LifetimeSource lifetime;
    std::map<std::string, core::ScopedConnection, std::less<>> heard;
    std::set<std::string, std::less<>> unknown;
    core::ScopedConnection started;
    bool appStarted = false;
};

} // namespace haylen::platform
