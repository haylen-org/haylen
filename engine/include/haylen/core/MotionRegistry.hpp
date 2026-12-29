#pragma once

#include <functional>
#include <memory>
#include <string>
#include <string_view>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/NamedStack.hpp"
#include "haylen/core/TweenMotion.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::core {

// The motions that plugins and apps add by name, which a value of a tween follows from its start to its end instead of a straight line, next to the motions of `TweenMotion`, such as jumps and paths. A motion stays until its owner ends or its connection is disconnected, and the tweens that already follow it keep their copy of it.
class MotionRegistry final {
  public:
    static constexpr std::string_view kService = "haylen.core.MotionRegistry";

    // Makes the shape of one value of a tween from the parameters that the tween gives the motion, such as its strength. What it throws reaches the caller that makes the tween.
    using Factory = std::function<std::shared_ptr<TweenMotion::Shape>(const Variant& parameters)>;

    // Adds a motion under a name that no other motion has. Returns the connection that removes it alone. Throws `std::invalid_argument` for an empty or taken name or an empty factory.
    Connection add(std::string name, Factory factory, Lifetime owner);

    // Makes the motion with the name for one value of a tween. Throws `std::invalid_argument` for a name of no motion.
    [[nodiscard]] std::shared_ptr<TweenMotion> make(std::string_view name, const Variant& parameters) const;

    void clear() noexcept;

  private:
    NamedStack<Factory> motions;
};

} // namespace haylen::core
