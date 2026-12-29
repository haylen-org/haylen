#include "TestPortSystem.hpp"

namespace haylen::platform {

std::string_view TestPortSystem::getName() noexcept {
    return "test-port";
}

SystemClient::Info TestPortSystem::getInfo() {
    return {.os = SystemClient::Os::Port, .osVersion = "1.0", .deviceModel = "Test port", .deviceKind = SystemClient::DeviceKind::Tv};
}

bool TestPortSystem::hasPointerDevice() noexcept {
    return false;
}

bool TestPortSystem::hasKeyRepeats() noexcept {
    return false;
}

bool TestPortSystem::hasEdgeBack() noexcept {
    return false;
}

} // namespace haylen::platform
