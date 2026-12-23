#pragma once

#include <exception>
#include <functional>
#include <memory>
#include <utility>

#include "haylen/contract/HaylenContract.h"

namespace haylen::core {

// Holds a callback that crosses the plugin contract and releases it exactly once, when the holder lets it go or `release` ends it first, which the holders of the engine do on the frame thread. The C++ layer makes the callbacks that it hands over with `make`, whose failures reach the code that invoked them as the exceptions they threw.
class ContractCallback final {
  public:
    ContractCallback() = default;
    explicit ContractCallback(HaylenCallback value) noexcept : callback(value) {}
    ~ContractCallback() {
        release();
    }

    ContractCallback(const ContractCallback&) = delete;
    ContractCallback& operator=(const ContractCallback&) = delete;
    ContractCallback(ContractCallback&& other) noexcept : callback(std::exchange(other.callback, {})) {}
    ContractCallback& operator=(ContractCallback&& other) noexcept {
        if (this != &other) {
            release();
            callback = std::exchange(other.callback, {});
        }
        return *this;
    }

    // Whether the callback can still be invoked, which it cannot once it was released or when it was never given.
    [[nodiscard]] bool isPresent() const noexcept {
        return callback.invoke != nullptr;
    }

    // Calls the callback with its arguments, and throws again what a callback that `make` made threw.
    void invoke(const HaylenStruct& arguments) const {
        std::exception_ptr& failure = getFailure();
        const std::exception_ptr outer = std::exchange(failure, nullptr);
        callback.invoke(callback.user, &arguments);
        const std::exception_ptr thrown = std::exchange(failure, outer);
        if (thrown) {
            std::rethrow_exception(thrown);
        }
    }

    void release() noexcept {
        const HaylenCallback released = std::exchange(callback, {});
        if (released.release != nullptr) {
            released.release(released.user);
        }
    }

    // Makes a callback of the contract from a function that receives the arguments as a struct of the C++ layer, such as `EventsClient::Delivery`, which frees the function once the receiver releases it.
    template <typename Arguments> [[nodiscard]] static HaylenCallback make(std::function<void(const Arguments&)> function) {
        auto box = std::make_unique<std::function<void(const Arguments&)>>(std::move(function));
        return {.invoke = &ContractCallback::invokeEntry<Arguments>, .user = box.release(), .release = &ContractCallback::releaseEntry<Arguments>};
    }

  private:
    template <typename Arguments> using CForm = decltype(Arguments::toC(std::declval<const Arguments&>()));

    // The failure of a callback that `make` made, which `invoke` throws again on the same thread once the callback returns.
    [[nodiscard]] static std::exception_ptr& getFailure() noexcept {
        thread_local std::exception_ptr failure;
        return failure;
    }

    // The header is the first member of every struct of the contract, so the pointer to the header is the pointer to the struct.
    template <typename Arguments> static void invokeEntry(void* user, const HaylenStruct* arguments) noexcept {
        try {
            const auto& function = *static_cast<const std::function<void(const Arguments&)>*>(user);
            function(Arguments::fromC(*reinterpret_cast<const CForm<Arguments>*>(arguments)));
        } catch (...) {
            getFailure() = std::current_exception();
        }
    }

    template <typename Arguments> static void releaseEntry(void* user) noexcept {
        const std::unique_ptr<std::function<void(const Arguments&)>> released(static_cast<std::function<void(const Arguments&)>*>(user));
    }

    HaylenCallback callback{};
};

} // namespace haylen::core
