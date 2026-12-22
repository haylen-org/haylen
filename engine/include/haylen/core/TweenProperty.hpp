#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <utility>

#include "haylen/core/TweenMotion.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/core/VariantMath.hpp"

namespace haylen::core {

// One value that a tween animates: how its start and end are found, how it travels between them and, optionally, the motion it follows instead of a straight line. Tracks read and write the value, and the property computes it from the eased progress.
class TweenProperty final {
  public:
    // The mode `To` ends at the given value and `From` starts at it, `By` ends at the current value plus the given offset, and `FromTo` gives both ends. The current value is read when the tween first renders, except for `From`, whose end is the value the target has when the tween is created.
    enum class Mode : std::uint8_t {
        To,
        From,
        By,
        FromTo,
    };

    // Blends the start and the end of the value at the eased progress in place of the blend of its kind, such as an interpolator that a plugin adds by name.
    using Interpolator = std::function<Variant(const Variant& from, const Variant& to, float progress)>;

    [[nodiscard]] static TweenProperty to(Variant end);
    [[nodiscard]] static TweenProperty from(Variant start);
    [[nodiscard]] static TweenProperty by(Variant offset);
    [[nodiscard]] static TweenProperty fromTo(Variant start, Variant end);

    void setInterpolation(VariantMath::Interpolation value) noexcept {
        interpolation = value;
    }
    [[nodiscard]] VariantMath::Interpolation getInterpolation() const noexcept {
        return interpolation;
    }

    void setInterpolator(Interpolator value) noexcept {
        interpolator = std::move(value);
    }

    void setMotion(std::shared_ptr<TweenMotion> value) noexcept {
        motion = std::move(value);
    }

    [[nodiscard]] Mode getMode() const noexcept {
        return mode;
    }

    [[nodiscard]] bool isBegun() const noexcept {
        return begun;
    }

    // The start and end values, which the modes other than `FromTo` resolve when the property begins.
    [[nodiscard]] const Variant& getStart() const noexcept {
        return start;
    }
    [[nodiscard]] const Variant& getEnd() const noexcept {
        return end;
    }

    // Resolves the start and end from the current value of the target, once.
    void begin(const Variant& current);

    // Takes back the values of a copy of the property, such as one that a snapshot of a simulation kept, and measures its motion again for them.
    void restore(const TweenProperty& state);

    // Computes the value at the eased progress. The parameter `loops` is the number of completed loops of an incremental tween, which shifts the range forward so every loop continues from where the previous one ended. Texts start over on every loop.
    [[nodiscard]] Variant evaluate(float progress, int loops) const;

    [[nodiscard]] float getDistance() const;

  private:
    [[nodiscard]] Variant blend(const Variant& from, const Variant& to, float progress) const;

    TweenProperty(Mode kind, Variant first, Variant second) : mode(kind), start(std::move(first)), end(std::move(second)) {}

    Mode mode;
    Variant start;
    Variant end;
    VariantMath::Interpolation interpolation = VariantMath::Interpolation::Linear;
    Interpolator interpolator;
    std::shared_ptr<TweenMotion> motion;
    bool begun = false;
};

} // namespace haylen::core
