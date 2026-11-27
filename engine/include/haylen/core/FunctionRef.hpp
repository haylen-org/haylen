#pragma once

#include <functional>
#include <memory>
#include <type_traits>
#include <utility>

namespace haylen::core {

template <typename Signature> class FunctionRef;

// Refers to a callable without owning it or allocating, for a function that a call runs before it returns, such as the body of `JobSystem::parallelFor`. The callable must outlive every call through the reference, which a lambda written in the arguments of the call does.
template <typename Result, typename... Args> class FunctionRef<Result(Args...)> final {
  public:
    template <typename Callable>
        requires(!std::is_same_v<std::remove_cvref_t<Callable>, FunctionRef> && std::is_invocable_r_v<Result, std::remove_reference_t<Callable>&, Args...>)
    FunctionRef(Callable&& callable) noexcept : call(&invokeCallable<std::remove_reference_t<Callable>>) {
        if constexpr (std::is_const_v<std::remove_reference_t<Callable>>) {
            target.constant = std::addressof(callable);
        } else {
            target.object = std::addressof(callable);
        }
    }

    Result operator()(Args... args) const {
        return call(target, std::forward<Args>(args)...);
    }

  private:
    // The callable, through the member that keeps its constness.
    union Target {
        void* object;
        const void* constant;
    };

    template <typename Callable> static Result invokeCallable(Target callable, Args&&... args) {
        if constexpr (std::is_const_v<Callable>) {
            return std::invoke(*static_cast<Callable*>(callable.constant), std::forward<Args>(args)...);
        } else {
            return std::invoke(*static_cast<Callable*>(callable.object), std::forward<Args>(args)...);
        }
    }

    Target target{};
    Result (*call)(Target callable, Args&&... args);
};

} // namespace haylen::core
