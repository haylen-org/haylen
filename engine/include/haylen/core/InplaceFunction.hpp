#pragma once

#include <cstddef>
#include <functional>
#include <new>
#include <type_traits>
#include <utility>

namespace haylen::core {

template <typename Signature> class InplaceFunction;

// A move-only function that keeps its callable inside itself and never allocates, for the jobs that the engine schedules every frame. A callable that does not fit its room, or that may throw when it moves, does not compile, and `fits` tells whether one does.
template <typename Result, typename... Args> class InplaceFunction<Result(Args...)> final {
  public:
    static constexpr std::size_t kCapacity = 64;

    template <typename Callable> static constexpr bool fits = sizeof(Callable) <= kCapacity && alignof(Callable) <= alignof(std::max_align_t) && std::is_nothrow_move_constructible_v<Callable>;

    InplaceFunction() noexcept = default;

    template <typename Callable>
        requires(!std::is_same_v<std::remove_cvref_t<Callable>, InplaceFunction> && std::is_invocable_r_v<Result, std::decay_t<Callable>&, Args...>)
    InplaceFunction(Callable&& callable) : operations(&kOperations<std::decay_t<Callable>>) {
        static_assert(fits<std::decay_t<Callable>>, "The callable of an inplace function must fit its room and move without throwing.");
        ::new (static_cast<void*>(storage)) std::decay_t<Callable>(std::forward<Callable>(callable));
    }

    ~InplaceFunction() {
        reset();
    }

    InplaceFunction(const InplaceFunction&) = delete;
    InplaceFunction& operator=(const InplaceFunction&) = delete;

    InplaceFunction(InplaceFunction&& other) noexcept : operations(std::exchange(other.operations, nullptr)) {
        if (operations != nullptr) {
            operations->relocate(other.storage, storage);
        }
    }

    InplaceFunction& operator=(InplaceFunction&& other) noexcept {
        if (this != &other) {
            reset();
            operations = std::exchange(other.operations, nullptr);
            if (operations != nullptr) {
                operations->relocate(other.storage, storage);
            }
        }

        return *this;
    }

    Result operator()(Args... args) {
        return operations->invoke(storage, std::forward<Args>(args)...);
    }

    [[nodiscard]] bool isEmpty() const noexcept {
        return operations == nullptr;
    }

    // Destroys the callable and what it holds, which leaves the function empty.
    void reset() noexcept {
        if (const Operations* current = std::exchange(operations, nullptr)) {
            current->destroy(storage);
        }
    }

  private:
    struct Operations {
        Result (*invoke)(void* callable, Args&&... args);
        void (*relocate)(void* from, void* to) noexcept;
        void (*destroy)(void* callable) noexcept;
    };

    template <typename Callable> static Result invokeCallable(void* callable, Args&&... args) {
        return std::invoke(*static_cast<Callable*>(callable), std::forward<Args>(args)...);
    }

    // Moves the callable into the other storage and destroys the one it leaves.
    template <typename Callable> static void relocateCallable(void* from, void* to) noexcept {
        auto* source = static_cast<Callable*>(from);
        ::new (to) Callable(std::move(*source));
        source->~Callable();
    }

    template <typename Callable> static void destroyCallable(void* callable) noexcept {
        static_cast<Callable*>(callable)->~Callable();
    }

    template <typename Callable> static constexpr Operations kOperations{&invokeCallable<Callable>, &relocateCallable<Callable>, &destroyCallable<Callable>};

    alignas(std::max_align_t) std::byte storage[kCapacity];
    const Operations* operations = nullptr;
};

} // namespace haylen::core
