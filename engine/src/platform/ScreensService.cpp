#include "platform/ScreensService.hpp"

#include <string>
#include <utility>

#include "platform/ContractBuffers.hpp"

namespace haylen::platform {

ScreensService::ScreensService(Open open, Cancel cancel) : openScreen(std::move(open)), cancelScreen(std::move(cancel)) {}

void ScreensService::open(const ScreensClient::Request& request) {
    openScreen(fromContract(request));
}

void ScreensService::cancel(std::uint64_t id) {
    cancelScreen(id);
}

ScreenRequest ScreensService::fromContract(const ScreensClient::Request& request) {
    Bridge::Payload params{.json = core::Json::parse(request.params), .buffers = ContractBuffers::copy(request.buffers), .views = ContractBuffers::share(request.views)};
    return {.id = request.id, .plugin = std::string(request.plugin), .screen = std::string(request.screen), .params = std::move(params), .state = core::Json::parse(request.state), .opaque = request.opaque};
}

} // namespace haylen::platform
