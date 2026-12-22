#include "platform/NativeHandlesService.hpp"

#include <utility>

namespace haylen::platform {

NativeHandlesService::NativeHandlesService(std::function<NativeHandlesClient::Handles()> value) noexcept : read(std::move(value)) {}

NativeHandlesClient::Handles NativeHandlesService::get() noexcept {
    return read();
}

} // namespace haylen::platform
