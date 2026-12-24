#pragma once

#include <format>
#include <memory>
#include <string_view>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/OwnedEntries.hpp"
#include "haylen/core/TypeRegistry.hpp"

namespace haylen::core {

// The objects of a registered type that a service of the contract shares with plugins by their handles, such as the skeletons of 2D. Each handle holds its object until it is released or its owner ends, and hands it out as an object of the type registry. The object gives the owner of itself back through `std::enable_shared_from_this`.
template <typename T> class SharedEntries final {
  public:
    // The word names an object in the sentences of the failures, such as `skeleton`.
    explicit SharedEntries(std::string_view objectWord) noexcept : word(objectWord) {}

    // Takes the engine, whose type registry holds the type and whose kernel turns the owners of the contract into lifetimes, once the plugin starts.
    void start(Engine& owner) noexcept {
        engine = &owner;
    }

    // Lets go of every object, once the plugin stops.
    void stop() {
        entries.clear();
    }

    [[nodiscard]] HaylenHandle add(std::shared_ptr<T> object, HaylenOwner owner) {
        return entries.add(std::move(object), engine->getKernel().getLifetimes().toLifetime(owner));
    }

    // Returns the object of a handle, which the pointer keeps while a call runs that may release the handle. Throws `ContractError` with `HAYLEN_RESULT_STALE` for a handle that was released or whose owner ended.
    [[nodiscard]] std::shared_ptr<T> get(HaylenHandle handle) const {
        const std::shared_ptr<T>* found = entries.find(handle);
        if (found == nullptr) {
            throw ContractError(HAYLEN_RESULT_STALE, std::format("The {} {} was released or its owner ended.", word, handle));
        }

        return *found;
    }

    // Returns the object of a handle as the contract hands it out. Throws as `get` does.
    [[nodiscard]] HaylenInstance getInstance(HaylenHandle handle) const {
        return {.type = engine->getTypes().get<T>().getId(), .pointer = get(handle).get()};
    }

    // Shares an object that a script, C++ or another service hands over. Throws `ContractError` with `HAYLEN_RESULT_INVALID` for an object of another type.
    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) {
        const TypeDescriptor& type = engine->getTypes().get<T>();
        if (instance.pointer == nullptr || instance.type != type.getId()) {
            throw ContractError(HAYLEN_RESULT_INVALID, std::format("The object is no {}. Hand over an object of the registered type \"{}\".", word, type.getName()));
        }

        return add(static_cast<T*>(instance.pointer)->shared_from_this(), owner);
    }

    void release(HaylenHandle handle) {
        entries.remove(handle, std::format("The {} {}", word, handle));
    }

  private:
    std::string_view word;
    Engine* engine = nullptr;
    OwnedEntries<std::shared_ptr<T>> entries{[](const std::shared_ptr<T>&) {}};
};

} // namespace haylen::core
