#pragma once

#include <array>
#include <cstddef>
#include <functional>
#include <new>
#include <type_traits>
#include <utility>

namespace haylen::core {

template <typename Signature> class InplaceFunction;

// A move-only function that keeps its callable inside itself and never allocates, for the jobs that the engine schedules every frame. A callable that does not fit its room, or that may throw when it moves, does not compile, and `kFits` tells whether one does.
template <typename Result, typename... Args> class InplaceFunction<Result(Args...)> final {
  public:
    static constexpr std::size_t kCapacity = 64;

    template <typename Callable> static constexpr bool kFits = sizeof(Callable) <= kCapacity && alignof(Callable) <= alignof(std::max_align_t) && std::is_nothrow_move_constructible_v<Callable>;

    InplaceFunction() noexcept = default;

    template <typename Callable>
        requires(!std::is_same_v<std::remove_cvref_t<Callable>, InplaceFunction> && std::is_invocable_r_v<Result, std::decay_t<Callable>&, Args...>)
    InplaceFunction(Callable&& callable) : operations(&kOperations<std::decay_t<Callable>>) {
        static_assert(kFits<std::decay_t<Callable>>, "The callable of an inplace function must fit its room and move without throwing.");
        ::new (static_cast<void*>(storage.data())) std::decay_t<Callable>(std::forward<Callable>(callable));
    }

    ~InplaceFunction() {
        reset();
    }

    InplaceFunction(const InplaceFunction&) = delete;
    InplaceFunction& operator=(const InplaceFunction&) = delete;

    InplaceFunction(InplaceFunction&& other) noexcept : operations(std::exchange(other.operations, nullptr)) {
        if (operations != nullptr) {
            operations->relocate(other.storage.data(), storage.data());
        }
    }

    InplaceFunction& operator=(InplaceFunction&& other) noexcept {
        if (this != &other) {
            reset();
            operations = std::exchange(other.operations, nullptr);
            if (operations != nullptr) {
                operations->relocate(other.storage.data(), storage.data());
            }
        }

        return *this;
    }

    Result operator()(Args... args) {
        return operations->invoke(storage.data(), std::forward<Args>(args)...);
    }

    [[nodiscard]] bool isEmpty() const noexcept {
        return operations == nullptr;
    }

    // Destroys the callable and what it holds, which leaves the function empty.
    void reset() noexcept {
        if (const Operations* current = std::exchange(operations, nullptr)) {
            current->destroy(storage.data());
        }
    }

  private:
    // The operations of one kind of callable. Its constructor sets every operation, so the constant of each kind is built by it and never by a default constructor that fills it with zeros.
    struct Operations {
        using Invoke = Result (*)(void* callable, Args&&... args);
        using Relocate = void (*)(void* from, void* to) noexcept;
        using Destroy = void (*)(void* callable) noexcept;

        constexpr Operations(Invoke invoker, Relocate relocator, Destroy destroyer) noexcept : invoke(invoker), relocate(relocator), destroy(destroyer) {}

        Invoke invoke;
        Relocate relocate;
        Destroy destroy;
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

    alignas(std::max_align_t) std::array<std::byte, kCapacity> storage;
    const Operations* operations = nullptr;
};

} // namespace haylen::core
