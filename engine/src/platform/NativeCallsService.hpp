#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/platform/NativeCallsProvider.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::platform {

// Provides `haylen.platform.NativeCalls` for a platform of the engine through the functions of its native parts of plugins, which take the buffers and the views of a call in the form of the bridge.
class NativeCallsService final : public NativeCallsProvider {
  public:
    using List = std::function<std::vector<std::string>()>;
    using Dispatch = std::function<void(std::uint64_t id, std::string_view method, std::string_view paramsJson, std::span<const std::vector<std::byte>> buffers, std::span<const varn::dataview::DataView> views)>;
    using Cancel = std::function<void(std::uint64_t id)>;
    using Deliver = std::function<void(std::string_view event, std::string_view payloadJson)>;
    using Report = std::function<void(std::string_view reportJson)>;

    // A platform whose embedder follows no errors of the app passes no `report`, since the engine logs every error and the native parts of plugins hear it through `deliver`.
    NativeCallsService(List list, Dispatch dispatch, Cancel cancel, Deliver deliver, Report report);

    [[nodiscard]] NativeCallsClient::Plugins getPlugins() override;
    void dispatch(const NativeCallsClient::Call& call) override;
    void cancel(std::uint64_t id) override;
    void deliver(std::string_view event, std::string_view payload) override;
    void reportError(std::string_view report) override;

  private:
    List listPlugins;
    Dispatch dispatchCall;
    Cancel cancelCall;
    Deliver deliverEvent;
    Report sendReport;
    std::vector<std::string> plugins;
    std::vector<HaylenString> pluginIds;
};

} // namespace haylen::platform
