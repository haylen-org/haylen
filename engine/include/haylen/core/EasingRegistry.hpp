#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/NamedStack.hpp"
#include "haylen/math/EasingCurve.hpp"

namespace haylen::core {

// The easing curves that plugins and apps add by name next to the standard curves, which a curve of the same name comes before while `BuiltInName` gives the full name of the standard one, such as `haylen.quadOut`, and which tweens and the transitions of scenes take by their names. A curve stays until its owner ends or its connection is disconnected, and the tweens that already ease with it keep their copy of it.
class EasingRegistry final {
  public:
    static constexpr std::string_view kService = "haylen.core.EasingRegistry";

    // Adds a curve under a name that no other added curve has. Returns the connection that removes it alone. Throws `std::invalid_argument` for an empty or taken name.
    Connection add(std::string name, math::EasingCurve curve, Lifetime owner);

    // Returns the standard curve or the added curve with the name, and the linear curve for an empty name. Throws `std::invalid_argument` for a name of no curve.
    [[nodiscard]] math::EasingCurve resolve(std::string_view name) const;

    // Returns the added curve or the standard curve with the name, or nothing for a name of no curve.
    [[nodiscard]] std::optional<math::EasingCurve> find(std::string_view name) const;

    void clear() noexcept;

  private:
    NamedStack<math::EasingCurve> curves;
};

} // namespace haylen::core
