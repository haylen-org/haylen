#pragma once

#include <functional>
#include <map>
#include <string>
#include <string_view>

#include "haylen/core/Lifetime.hpp"
#include "haylen/core/TweenProperty.hpp"

namespace haylen::core {

// The interpolators that plugins and apps add by name, which blend the start and the end of a value of a tween in place of the blend of its kind, such as colors in a color space of their own or a value of a type of a plugin. An interpolator stays until its owner ends or it is removed, and the tweens that already blend with it keep their copy of it.
class InterpolatorRegistry final {
  public:
    static constexpr std::string_view kService = "haylen.core.InterpolatorRegistry";

    // Adds an interpolator under a name that no other interpolator has. Throws `std::invalid_argument` for an empty or taken name or an empty interpolator.
    void add(std::string name, TweenProperty::Interpolator interpolator, Lifetime owner);

    // Removes an interpolator that was added. Throws `std::invalid_argument` for a name that no added interpolator has.
    void remove(std::string_view name);

    // Returns the interpolator with the name. Throws `std::invalid_argument` for a name of no interpolator.
    [[nodiscard]] TweenProperty::Interpolator resolve(std::string_view name) const;

    void clear() noexcept;

  private:
    struct Entry {
        TweenProperty::Interpolator interpolator;
        Lifetime owner;
    };

    std::map<std::string, Entry, std::less<>> interpolators;
};

} // namespace haylen::core
