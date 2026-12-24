#include "gpu/LentGlContext.hpp"

namespace haylen::gpu {

GlContext* LentGlContext::find(GlContextClient context) noexcept {
    const auto* const lent = dynamic_cast<const LentGlContext*>(GlContextProvider::findProvider(context.getObject()));
    return lent != nullptr ? &lent->context : nullptr;
}

void LentGlContext::makeCurrent() {
    context.makeCurrent();
}

void LentGlContext::swapBuffers() {
    context.swapBuffers();
}

void LentGlContext::setSwapInterval(std::int32_t value) {
    context.setSwapInterval(value);
}

std::uint64_t LentGlContext::getProcAddress(std::string_view name) {
    return reinterpret_cast<std::uintptr_t>(context.getProcAddress(std::string(name).c_str()));
}

std::int32_t LentGlContext::getLossCount() noexcept {
    return context.getLossCount();
}

std::string_view LentGlContext::showDisplayP3() {
    refusal = context.showDisplayP3();
    return refusal;
}

NativeHandles LentGlContext::getNativeHandles() {
    return context.getNativeHandles();
}

} // namespace haylen::gpu
