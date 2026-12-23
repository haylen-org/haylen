#pragma once

#include <string>
#include <string_view>

#include "haylen/core/Lifetime.hpp"
#include "haylen/core/OwnedValues.hpp"
#include "haylen/core/TweenProperty.hpp"

namespace haylen::core {

// The interpolators that plugins and apps add by name, which blend the start and the end of a value of a tween in place of the blend of its kind, such as colors in a color space of their own or a value of a type of a plugin. An interpolator stays until its owner ends or it is removed, and the tweens that already blend with it keep their copy of it.
class InterpolatorRegistry final {
  public:
    static constexpr std::string_view kService = "haylen.core.InterpolatorRegistry";

    using Id = OwnedValues<TweenProperty::Interpolator>::Id;

    // Adds an interpolator under a name that no other interpolator has. Returns the id of the interpolator. Throws `std::invalid_argument` for an empty or taken name or an empty interpolator.
    Id add(std::string name, TweenProperty::Interpolator interpolator, Lifetime owner);

    // Removes an interpolator that was added. Throws `std::invalid_argument` for a name that no added interpolator has.
    void remove(std::string_view name);

    // Removes the interpolator with the id alone, never another one that took its name, or returns `false` for an interpolator that left.
    [[nodiscard]] bool remove(Id id);

    // Returns the interpolator with the name. Throws `std::invalid_argument` for a name of no interpolator.
    [[nodiscard]] TweenProperty::Interpolator resolve(std::string_view name) const;

    void clear() noexcept;

  private:
    OwnedValues<TweenProperty::Interpolator> interpolators;
};

} // namespace haylen::core
