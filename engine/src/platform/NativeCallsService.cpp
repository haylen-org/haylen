#include "platform/NativeCallsService.hpp"

#include <utility>

#include "platform/ContractBuffers.hpp"

namespace haylen::platform {

NativeCallsService::NativeCallsService(List list, Dispatch dispatch, Cancel cancel, Report report) : listPlugins(std::move(list)), dispatchCall(std::move(dispatch)), cancelCall(std::move(cancel)), sendReport(std::move(report)) {}

// The ids stay valid until the next call, which reads the list of the platform again.
NativeCallsClient::Plugins NativeCallsService::getPlugins() {
    plugins = listPlugins();
    pluginIds = ContractBuffers::toC(plugins);
    return {.ids = pluginIds};
}

// The handlers of the platform take their own references to the views that they keep past the call.
void NativeCallsService::dispatch(const NativeCallsClient::Call& call) {
    const std::vector<std::vector<std::byte>> buffers = ContractBuffers::copy(call.buffers);
    const std::vector<varn::dataview::DataView> views = ContractBuffers::share(call.views);
    dispatchCall(call.id, call.method, call.params, buffers, views);
}

void NativeCallsService::cancel(std::uint64_t id) {
    cancelCall(id);
}

void NativeCallsService::reportError(std::string_view report) {
    sendReport(report);
}

} // namespace haylen::platform
