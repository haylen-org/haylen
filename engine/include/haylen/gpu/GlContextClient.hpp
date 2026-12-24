// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `32d75b02523f90dd6d2a3c7e421f17930db5c8d1a5d85a5e195b61744b48784b`.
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

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->makeCurrent == nullptr) {
            return "the function \"makeCurrent\"";
        }
        if (table->swapBuffers == nullptr) {
            return "the function \"swapBuffers\"";
        }
        if (table->setSwapInterval == nullptr) {
            return "the function \"setSwapInterval\"";
        }
        if (table->getProcAddress == nullptr) {
            return "the function \"getProcAddress\"";
        }
        if (table->getLossCount == nullptr) {
            return "the function \"getLossCount\"";
        }
        if (table->showDisplayP3 == nullptr) {
            return "the function \"showDisplayP3\"";
        }
        if (table->getNativeHandles == nullptr) {
            return "the function \"getNativeHandles\"";
        }
        return {};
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
