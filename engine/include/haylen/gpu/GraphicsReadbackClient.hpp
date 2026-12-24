// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `8b2027979d56574576d4a68a9ca0fc944a4f4631d6dc93ba3afdaccfb6b8f08a`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGpu.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::gpu {

// The client of the interface `haylen.gpu.GraphicsReadback`, which calls the table of its provider. A copy of an image or a buffer to memory that the processor reads.
class GraphicsReadbackClient final {
  public:
    // What the copy holds.
    struct Copy {
        bool finished{};
        std::span<const std::byte> bytes{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuGraphicsReadbackCopy toC(const Copy& value) noexcept {
            HaylenGpuGraphicsReadbackCopy result{};
            result.header.type = HAYLEN_GPU_GRAPHICS_READBACK_COPY_TYPE;
            result.header.next = value.next;
            result.finished = value.finished;
            result.bytes = haylen::core::ContractValues::toC(value.bytes);
            return result;
        }
        [[nodiscard]] static Copy fromC(const HaylenGpuGraphicsReadbackCopy& value) noexcept {
            Copy result;
            result.finished = value.finished;
            result.bytes = haylen::core::ContractValues::fromC(value.bytes);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.gpu.GraphicsReadback";

    GraphicsReadbackClient() = default;
    explicit GraphicsReadbackClient(HaylenObject object) noexcept : table(static_cast<const HaylenGpuGraphicsReadbackTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->poll == nullptr) {
            return "the function \"poll\"";
        }
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
    }

    [[nodiscard]] GraphicsReadbackClient::Copy poll() const {
        HaylenGpuGraphicsReadbackCopy result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->poll(self, &result, failure.getError());
        failure.check(code, kName, "poll");
        return GraphicsReadbackClient::Copy::fromC(result);
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenGpuGraphicsReadbackTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::gpu
