#pragma once

#include <functional>
#include <memory>
#include <string>
#include <string_view>

#include "haylen/core/Lifetime.hpp"
#include "haylen/core/OwnedValues.hpp"
#include "haylen/core/TweenMotion.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::core {

// The motions that plugins and apps add by name, which a value of a tween follows from its start to its end instead of a straight line, next to the motions of `TweenMotion`, such as jumps and paths. A motion stays until its owner ends or it is removed, and the tweens that already follow it keep their copy of it.
class MotionRegistry final {
  public:
    static constexpr std::string_view kService = "haylen.core.MotionRegistry";

    // Makes the shape of one value of a tween from the parameters that the tween gives the motion, such as its strength. What it throws reaches the caller that makes the tween.
    using Factory = std::function<std::shared_ptr<TweenMotion::Shape>(const Variant& parameters)>;

    using Id = OwnedValues<Factory>::Id;

    // Adds a motion under a name that no other motion has. Returns the id of the motion. Throws `std::invalid_argument` for an empty or taken name or an empty factory.
    Id add(std::string name, Factory factory, Lifetime owner);

    // Removes a motion that was added. Throws `std::invalid_argument` for a name that no added motion has.
    void remove(std::string_view name);

    // Removes the motion with the id alone, never another one that took its name, or returns `false` for a motion that left.
    [[nodiscard]] bool remove(Id id);

    // Makes the motion with the name for one value of a tween. Throws `std::invalid_argument` for a name of no motion.
    [[nodiscard]] std::shared_ptr<TweenMotion> make(std::string_view name, const Variant& parameters) const;

    void clear() noexcept;

  private:
    OwnedValues<Factory> motions;
};

} // namespace haylen::core
