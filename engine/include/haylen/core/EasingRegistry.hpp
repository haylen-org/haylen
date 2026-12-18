#pragma once

#include <functional>
#include <map>
#include <string>
#include <string_view>

#include "haylen/core/Lifetime.hpp"
#include "haylen/math/EasingCurve.hpp"

namespace haylen::core {

// The easing curves that plugins and apps add by name next to the standard curves, which tweens and the transitions of scenes take by their names. A curve stays until its owner ends or it is removed, and the tweens that already ease with it keep their copy of it.
class EasingRegistry final {
  public:
    static constexpr std::string_view kService = "haylen.core.EasingRegistry";

    // Adds a curve under a name that no standard curve and no other curve has. Throws `std::invalid_argument` for an empty or taken name.
    void add(std::string name, math::EasingCurve curve, Lifetime owner);

    // Removes a curve that was added. Throws `std::invalid_argument` for a name that no added curve has.
    void remove(std::string_view name);

    // Returns the standard curve or the added curve with the name, and the linear curve for an empty name. Throws `std::invalid_argument` for a name of no curve.
    [[nodiscard]] math::EasingCurve resolve(std::string_view name) const;

    // Returns the added curve with the name, or nothing for a name that no curve that lasts has.
    [[nodiscard]] const math::EasingCurve* find(std::string_view name) const noexcept;

    void clear() noexcept;

  private:
    struct Entry {
        math::EasingCurve curve;
        Lifetime owner;
    };

    std::map<std::string, Entry, std::less<>> curves;
};

} // namespace haylen::core
