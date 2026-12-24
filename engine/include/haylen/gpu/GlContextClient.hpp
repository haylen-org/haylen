// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `b704b0a308ba09e1ff802d50daf82a30277b53049735b17c270d26a22e1393c9`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGpu.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/gpu/NativeHandles.hpp"

namespace haylen::gpu {

// The client of the interface `haylen.gpu.GlContext`, which calls the table of its provider. The context of OpenGL, OpenGL ES or WebGL2 that the platform makes with a window, since the pixel format of such a window is chosen before it opens.
class GlContextClient final {
  public:
    static constexpr std::string_view kName = "haylen.gpu.GlContext";

    GlContextClient() = default;
    explicit GlContextClient(HaylenObject object) noexcept : table(static_cast<const HaylenGpuGlContextTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void makeCurrent() const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->makeCurrent(self, failure.getError());
        failure.check(code, kName, "makeCurrent");
    }

    void swapBuffers() const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->swapBuffers(self, failure.getError());
        failure.check(code, kName, "swapBuffers");
    }

    void setSwapInterval(std::int32_t value) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setSwapInterval(self, value, failure.getError());
        failure.check(code, kName, "setSwapInterval");
    }

    [[nodiscard]] std::uint64_t getProcAddress(std::string_view name) const {
        uint64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getProcAddress(self, haylen::core::ContractValues::toC(name), &result, failure.getError());
        failure.check(code, kName, "getProcAddress");
        return result;
    }

    [[nodiscard]] std::int32_t getLossCount() const noexcept {
        return table->getLossCount(self);
    }

    [[nodiscard]] std::string_view showDisplayP3() const {
        HaylenString result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->showDisplayP3(self, &result, failure.getError());
        failure.check(code, kName, "showDisplayP3");
        return haylen::core::ContractValues::fromC(result);
    }

    [[nodiscard]] NativeHandles getNativeHandles() const {
        HaylenGpuNativeHandles result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getNativeHandles(self, &result, failure.getError());
        failure.check(code, kName, "getNativeHandles");
        return NativeHandles::fromC(result);
    }

  private:
    const HaylenGpuGlContextTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::gpu
