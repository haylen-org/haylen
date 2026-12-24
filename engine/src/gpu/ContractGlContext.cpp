#include "gpu/ContractGlContext.hpp"

#include <cstdint>

namespace haylen::gpu {

void ContractGlContext::makeCurrent() {
    client.makeCurrent();
}

void ContractGlContext::swapBuffers() {
    client.swapBuffers();
}

void ContractGlContext::setSwapInterval(int value) {
    client.setSwapInterval(value);
}

void* ContractGlContext::getProcAddress(const char* name) {
    return reinterpret_cast<void*>(static_cast<std::uintptr_t>(client.getProcAddress(name)));
}

int ContractGlContext::getLossCount() const noexcept {
    return client.getLossCount();
}

std::string ContractGlContext::showDisplayP3() {
    return std::string(client.showDisplayP3());
}

NativeHandles ContractGlContext::getNativeHandles() const {
    return client.getNativeHandles();
}

} // namespace haylen::gpu
