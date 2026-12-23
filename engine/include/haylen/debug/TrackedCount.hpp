#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>

#include "haylen/debug/ObjectAccount.hpp"
#include "haylen/debug/ObjectCounter.hpp"

namespace haylen::debug {

// Counts the changing number of objects that one owner holds, such as the particles of an emitter or the bodies of a physics world, for as long as the owner lives. The owner reports its count when it changes, and the difference counts as created or destroyed objects, also in the `ObjectAccount` of the thread that made the count, where there is one.
class TrackedCount final {
  public:
    explicit TrackedCount(ObjectCounter& kind) noexcept : counter(&kind), account(ObjectAccount::getCurrent()) {}
    TrackedCount(const TrackedCount& other) noexcept : TrackedCount(*other.counter) {
        set(other.count);
    }
    TrackedCount& operator=(const TrackedCount& other) noexcept {
        set(other.count);
        return *this;
    }
    ~TrackedCount() {
        set(0);
    }

    void set(std::size_t value) noexcept {
        if (value > count) {
            counter->add(value - count);
        } else if (value < count) {
            counter->remove(count - value);
        }

        if (account && value != count) {
            account->add(*counter, static_cast<std::int64_t>(value) - static_cast<std::int64_t>(count), 0);
        }

        count = value;
    }
    [[nodiscard]] std::size_t get() const noexcept {
        return count;
    }

  private:
    ObjectCounter* counter;
    std::shared_ptr<ObjectAccount> account;
    std::size_t count = 0;
};

} // namespace haylen::debug
