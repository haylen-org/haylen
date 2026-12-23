#pragma once

#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace haylen::debug {

class ObjectCounter;

// The objects that one part of the process made and that still live, by kind, such as those of an embedded app, so what is left once that part ended is what it leaked. A thread makes its objects for the account of its innermost `Scope`, the tasks of a job system for the account of the thread that made the job system, and an object stays in the account it was made for until it is destroyed, on whatever thread. `TrackedObject` and `TrackedCount` count into the account of the thread that made them, and cost nothing more on a thread without one.
class ObjectAccount final {
  public:
    // The objects of one kind that live, with the memory they report.
    struct Entry {
        std::string name;
        std::uint64_t count = 0;
        std::int64_t bytes = 0;

        [[nodiscard]] bool operator==(const Entry&) const = default;
    };

    // Makes the objects of this thread count into an account, or into none, until the scope ends.
    class Scope final {
      public:
        explicit Scope(std::shared_ptr<ObjectAccount> account) noexcept;
        ~Scope();

        Scope(const Scope&) = delete;
        Scope& operator=(const Scope&) = delete;

      private:
        std::shared_ptr<ObjectAccount> outer;
    };

    // The account that the objects of this thread count into, or null.
    [[nodiscard]] static const std::shared_ptr<ObjectAccount>& getCurrent() noexcept;

    // Counts objects of the kind that came, or that went with a negative count, and the change of the memory they report.
    void add(const ObjectCounter& kind, std::int64_t count, std::int64_t bytes);

    // The kinds with an object that lives, in order of name.
    [[nodiscard]] std::vector<Entry> getEntries() const;

  private:
    struct Slot {
        const ObjectCounter* kind = nullptr;
        std::int64_t count = 0;
        std::int64_t bytes = 0;
    };

    [[nodiscard]] static std::shared_ptr<ObjectAccount>& getThreadAccount() noexcept;

    mutable std::mutex mutex;
    std::vector<Slot> slots;
};

} // namespace haylen::debug
