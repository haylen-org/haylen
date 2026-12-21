#pragma once

#include <any>
#include <memory>
#include <stdexcept>
#include <typeindex>
#include <unordered_map>
#include <utility>

namespace haylen::platform {

// The instances of the capabilities of a runtime, which the process keeps for its whole life so the calls of the system that carry no data pointer reach them through the process, such as the delegates that UIKit makes, the JNI functions of Android and the exports of a web page. The runtime adds each one once by its type while it provides its services, before the process starts, so every later read is safe from any thread.
class RuntimeCapabilities final {
  public:
    template <typename T> void add(std::shared_ptr<T> capability) {
        const auto [entry, added] = capabilities.try_emplace(std::type_index(typeid(T)), std::move(capability));
        if (!added) {
            throw std::logic_error("The runtime of the platform adds one instance of each capability. Add each capability once.");
        }
    }

    // The instance of the capability, or null where the runtime has none, such as the turn screen of an iPhone.
    template <typename T> [[nodiscard]] T* find() const noexcept {
        const auto found = capabilities.find(std::type_index(typeid(T)));
        if (found == capabilities.end()) {
            return nullptr;
        }

        const auto* capability = std::any_cast<std::shared_ptr<T>>(&found->second);
        return capability != nullptr ? capability->get() : nullptr;
    }

    // The instance of a capability that the runtime always has. Throws `std::logic_error` when it has none.
    template <typename T> [[nodiscard]] T& get() const {
        T* capability = find<T>();
        if (capability == nullptr) {
            throw std::logic_error("The runtime of the platform lacks a capability that it always provides. Add it while the runtime provides its services.");
        }

        return *capability;
    }

  private:
    std::unordered_map<std::type_index, std::any> capabilities;
};

} // namespace haylen::platform
