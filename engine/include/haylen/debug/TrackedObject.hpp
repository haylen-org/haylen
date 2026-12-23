#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>

#include "haylen/debug/ObjectAccount.hpp"
#include "haylen/debug/ObjectCounter.hpp"

namespace haylen::debug {

// Counts one object in a counter for as long as it lives, together with the memory it reports. A class counts its objects by holding one as a member. The object also counts in the `ObjectAccount` of the thread that made it, where there is one. A copy counts as a new object that holds no memory yet, a move counts where the object that it moves counts and takes its memory along, such as in a list that grows, and assignment changes nothing, since the object stays the same.
class TrackedObject final {
  public:
    explicit TrackedObject(ObjectCounter& kind) noexcept : counter(&kind), account(ObjectAccount::getCurrent()) {
        counter->add();
        if (account) {
            account->add(*counter, 1, 0);
        }
    }
    TrackedObject(const TrackedObject& other) noexcept : TrackedObject(*other.counter) {}
    TrackedObject(TrackedObject&& other) noexcept : counter(other.counter), account(other.account), bytes(std::exchange(other.bytes, 0)) {
        counter->add();
        if (account) {
            account->add(*counter, 1, 0);
        }
    }
    TrackedObject& operator=(const TrackedObject&) noexcept {
        return *this;
    }
    ~TrackedObject() {
        counter->addBytes(-bytes);
        counter->remove();
        if (account) {
            account->add(*counter, -1, -bytes);
        }
    }

    // Reports how much memory the object holds now, replacing what it reported before.
    void setBytes(std::size_t value) noexcept {
        const auto next = static_cast<std::int64_t>(value);
        counter->addBytes(next - bytes);
        if (account) {
            account->add(*counter, 0, next - bytes);
        }

        bytes = next;
    }
    [[nodiscard]] std::size_t getBytes() const noexcept {
        return static_cast<std::size_t>(bytes);
    }

  private:
    ObjectCounter* counter;
    std::shared_ptr<ObjectAccount> account;
    std::int64_t bytes = 0;
};

} // namespace haylen::debug
