#pragma once

#include <cstddef>
#include <optional>
#include <type_traits>
#include <utility>
#include <variant>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/TypeRegistry.hpp"

namespace haylen::physics {

// The helpers of a world that several classes make, such as the vehicles on wheels and on tracks, as a variant of pointers to those classes: the calls that every class has, and the way in and out of the registered types that scripts and plugins share them as.
class HelperVariants final {
  public:
    template <typename... Kinds> [[nodiscard]] static bool isValid(const std::variant<Kinds*...>& helper) noexcept {
        return std::visit([](const auto* known) { return known->isValid(); }, helper);
    }

    template <typename... Kinds> [[nodiscard]] static const void* getAddress(const std::variant<Kinds*...>& helper) noexcept {
        return std::visit([](const auto* known) { return static_cast<const void*>(known); }, helper);
    }

    template <typename... Kinds> [[nodiscard]] static core::Lifetime getLifetime(const std::variant<Kinds*...>& helper) {
        return std::visit([](const auto* known) { return known->getLifetime(); }, helper);
    }

    template <typename... Kinds> [[nodiscard]] static HaylenInstance toInstance(const core::TypeRegistry& types, const std::variant<Kinds*...>& helper) {
        // clang-format off
        return std::visit([&types](auto* known) -> HaylenInstance {
            return {.type = types.get<std::remove_pointer_t<decltype(known)>>().getId(), .pointer = known};
        }, helper);
        // clang-format on
    }

    // Returns the helper of the variant that an object holds, or nothing for no object and for one of another type.
    template <typename Variant> [[nodiscard]] static std::optional<Variant> fromInstance(const core::TypeRegistry& types, HaylenInstance instance) {
        return find<Variant>(types, instance, std::make_index_sequence<std::variant_size_v<Variant>>());
    }

  private:
    template <typename Variant, std::size_t... Places> [[nodiscard]] static std::optional<Variant> find(const core::TypeRegistry& types, HaylenInstance instance, std::index_sequence<Places...>) {
        std::optional<Variant> found;
        (take<std::remove_pointer_t<std::variant_alternative_t<Places, Variant>>>(types, instance, found), ...);
        return found;
    }

    template <typename Kind, typename Variant> static void take(const core::TypeRegistry& types, HaylenInstance instance, std::optional<Variant>& found) {
        if (instance.pointer != nullptr && instance.type == types.get<Kind>().getId()) {
            found.emplace(static_cast<Kind*>(instance.pointer));
        }
    }
};

} // namespace haylen::physics
