#pragma once

#include <exception>
#include <functional>
#include <type_traits>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractStruct.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::core {

// Collects the items that a call of the contract writes into a sink, each handed to a function as a struct of the C++ layer, such as `FileCodecClient::Chunk`. No failure of the function crosses the contract: the collector keeps the first one, or the refusal of an item of another type, takes no item after it and throws it from `check` once the call returned, so a caller never goes on with a part of the items.
template <typename Item> class SinkCollector final {
  public:
    explicit SinkCollector(std::function<void(const Item&)> function) : take(std::move(function)) {}

    SinkCollector(const SinkCollector&) = delete;
    SinkCollector& operator=(const SinkCollector&) = delete;

    // The sink that the call writes into, which lasts as long as the collector.
    [[nodiscard]] HaylenSink getSink() noexcept {
        return {.write = &SinkCollector::write, .user = this};
    }

    // Throws the failure that the collector kept.
    void check() const {
        if (failure) {
            std::rethrow_exception(failure);
        }
    }

  private:
    static void write(void* user, const void* item) {
        // clang-format off
        platform::BoundaryGuard::run(__func__, [user, item] {
            static_cast<SinkCollector*>(user)->collect(item);
        });
        // clang-format on
    }

    void collect(const void* item) noexcept {
        if (failure) {
            return;
        }

        try {
            take(ContractStruct::read<Item>(item));
        } catch (...) {
            failure = std::current_exception();
        }
    }

    std::function<void(const Item&)> take;
    std::exception_ptr failure;
};

} // namespace haylen::core
