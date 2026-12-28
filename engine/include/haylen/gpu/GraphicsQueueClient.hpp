// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `39440addbacf6e1efeddf14d4f68c69c4b21f260430488bdde97c0a14d271725`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGpu.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::gpu {

// The client of the interface `haylen.gpu.GraphicsQueue`, which calls the table of its provider. A queue of the engine that runs work on its workers, one at a time in the order it was posted, on which a GPU device compiles and writes files. A queue that a call hands over lasts for that call and one of `haylen.gpu.Device` while that service runs, while the works that were posted go on after it, and a device of the engine takes the queues of the engine alone.
class GraphicsQueueClient final {
  public:
    // What a work of the queue receives on the thread of its worker.
    struct Run {
        static constexpr std::uint64_t kType = HAYLEN_GPU_GRAPHICS_QUEUE_RUN_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.GraphicsQueue.Run";

        std::uint64_t order{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuGraphicsQueueRun toC(const Run& value) noexcept {
            HaylenGpuGraphicsQueueRun result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.order = value.order;
            return result;
        }
        [[nodiscard]] static Run fromC(const HaylenGpuGraphicsQueueRun& value) noexcept {
            Run result;
            result.order = value.order;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.gpu.GraphicsQueue";

    GraphicsQueueClient() = default;
    explicit GraphicsQueueClient(HaylenObject object) noexcept : table(static_cast<const HaylenGpuGraphicsQueueTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->post == nullptr) {
            return "the function \"post\"";
        }
        return {};
    }

    void post(HaylenCallback work) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->post(self, work, failure.getError());
        failure.check(code, kName, "post");
    }

  private:
    const HaylenGpuGraphicsQueueTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::gpu
