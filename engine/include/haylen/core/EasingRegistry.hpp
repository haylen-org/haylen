#pragma once

#include <string>
#include <string_view>

#include "haylen/core/Lifetime.hpp"
#include "haylen/core/OwnedValues.hpp"
#include "haylen/math/EasingCurve.hpp"

namespace haylen::core {

// The easing curves that plugins and apps add by name next to the standard curves, which tweens and the transitions of scenes take by their names. A curve stays until its owner ends or it is removed, and the tweens that already ease with it keep their copy of it.
class EasingRegistry final {
  public:
    static constexpr std::string_view kService = "haylen.core.EasingRegistry";

    using Id = OwnedValues<math::EasingCurve>::Id;

    // Adds a curve under a name that no standard curve and no other curve has. Returns the id of the curve. Throws `std::invalid_argument` for an empty or taken name.
    Id add(std::string name, math::EasingCurve curve, Lifetime owner);

    // Removes a curve that was added. Throws `std::invalid_argument` for a name that no added curve has.
    void remove(std::string_view name);

    // Removes the curve with the id alone, never another one that took its name, or returns `false` for a curve that left.
    [[nodiscard]] bool remove(Id id);

    // Returns the standard curve or the added curve with the name, and the linear curve for an empty name. Throws `std::invalid_argument` for a name of no curve.
    [[nodiscard]] math::EasingCurve resolve(std::string_view name) const;

    // Returns the added curve with the name, or nothing for a name that no curve that lasts has.
    [[nodiscard]] const math::EasingCurve* find(std::string_view name) const noexcept;

    void clear() noexcept;

  private:
    OwnedValues<math::EasingCurve> curves;
};

} // namespace haylen::core
