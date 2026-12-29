// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `caac1bccb37bc340517d4e479e746188b83af68357293541fc2c0787f99dfe05`.
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGpu.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/gpu/WindowTransactionsListenerClient.hpp"

namespace haylen::gpu {

// The client of the interface `haylen.gpu.WindowTransactions`, which calls the table of its provider. The transactions of a window that the platform hands a device whose swapchain joins none, such as the swapchain of Vulkan on Android. A frame that presents with the window draws into a buffer of the device, which the platform shows over the surface in the transaction that moves the native views of the frame, and the next frame that presents through the swapchain hides it again.
class WindowTransactionsClient final {
  public:
    // The color space of the colors of a frame.
    enum class ColorSpace : std::uint32_t {
        Srgb,
        DisplayP3,
        ExtendedLinearSrgb,
    };

    // A frame that a buffer holds.
    struct Frame {
        static constexpr std::uint64_t kType = HAYLEN_GPU_WINDOW_TRANSACTIONS_FRAME_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.WindowTransactions.Frame";

        std::uint32_t id{};
        std::uint64_t buffer{};
        bool hasFence{};
        std::int32_t fence{};
        std::int32_t turns{};
        std::int32_t width{};
        std::int32_t height{};
        WindowTransactionsClient::ColorSpace colorSpace{};
        bool opaque{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuWindowTransactionsFrame toC(const Frame& value) noexcept {
            HaylenGpuWindowTransactionsFrame result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.id = value.id;
            result.buffer = value.buffer;
            result.hasFence = value.hasFence;
            result.fence = value.fence;
            result.turns = value.turns;
            result.width = value.width;
            result.height = value.height;
            result.colorSpace = static_cast<std::uint32_t>(value.colorSpace);
            result.opaque = value.opaque;
            return result;
        }
        [[nodiscard]] static Frame fromC(const HaylenGpuWindowTransactionsFrame& value) noexcept {
            Frame result;
            result.id = value.id;
            result.buffer = value.buffer;
            result.hasFence = value.hasFence;
            result.fence = value.fence;
            result.turns = value.turns;
            result.width = value.width;
            result.height = value.height;
            result.colorSpace = static_cast<WindowTransactionsClient::ColorSpace>(value.colorSpace);
            result.opaque = value.opaque;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.gpu.WindowTransactions";

    WindowTransactionsClient() = default;
    explicit WindowTransactionsClient(HaylenObject object) noexcept : table(static_cast<const HaylenGpuWindowTransactionsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->isAvailable == nullptr) {
            return "the function \"isAvailable\"";
        }
        if (table->listen == nullptr) {
            return "the function \"listen\"";
        }
        if (table->isCommitted == nullptr) {
            return "the function \"isCommitted\"";
        }
        if (table->present == nullptr) {
            return "the function \"present\"";
        }
        if (table->preparePlainPresent == nullptr) {
            return "the function \"preparePlainPresent\"";
        }
        return {};
    }

    [[nodiscard]] bool isAvailable() const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->isAvailable(self, &result, failure.getError());
        failure.check(code, kName, "isAvailable");
        return result;
    }

    void listen(WindowTransactionsListenerClient listener) const noexcept {
        table->listen(self, listener.getObject());
    }

    [[nodiscard]] bool isCommitted() const noexcept {
        return table->isCommitted(self);
    }

    void present(const WindowTransactionsClient::Frame& frame) const {
        const HaylenGpuWindowTransactionsFrame frameValue = WindowTransactionsClient::Frame::toC(frame);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->present(self, &frameValue, failure.getError());
        failure.check(code, kName, "present");
    }

    [[nodiscard]] bool preparePlainPresent() const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->preparePlainPresent(self, &result, failure.getError());
        failure.check(code, kName, "preparePlainPresent");
        return result;
    }

  private:
    const HaylenGpuWindowTransactionsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::gpu

namespace haylen::core {

template <> struct EnumNames<haylen::gpu::WindowTransactionsClient::ColorSpace> : EnumTable<haylen::gpu::WindowTransactionsClient::ColorSpace> {
    static constexpr std::array<Entry, 3> kNames{{{"srgb", Value::Srgb}, {"displayP3", Value::DisplayP3}, {"extendedLinearSrgb", Value::ExtendedLinearSrgb}}};
};

} // namespace haylen::core
