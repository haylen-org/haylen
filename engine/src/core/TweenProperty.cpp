#include "haylen/core/TweenProperty.hpp"

#include <utility>

namespace haylen::core {

TweenProperty TweenProperty::to(Variant end) {
    return {Mode::To, {}, std::move(end)};
}

TweenProperty TweenProperty::from(Variant start) {
    return {Mode::From, std::move(start), {}};
}

TweenProperty TweenProperty::by(Variant offset) {
    return {Mode::By, {}, std::move(offset)};
}

TweenProperty TweenProperty::fromTo(Variant start, Variant end) {
    return {Mode::FromTo, std::move(start), std::move(end)};
}

void TweenProperty::begin(const Variant& current) {
    if (begun) {
        return;
    }

    switch (mode) {
    case Mode::To:
        start = current;
        break;
    case Mode::From:
        end = current;
        break;
    case Mode::By:
        end = VariantMath::add(current, end);
        start = current;
        break;
    case Mode::FromTo:
        break;
    }

    // Mixing checks the kinds, and doing it here reports a mismatch when the tween starts instead of in the middle of it.
    (void)VariantMath::mix(start, end, 0.0F, interpolation);

    if (motion) {
        motion->prepare(start, end);
    }

    begun = true;
}

void TweenProperty::restore(const TweenProperty& state) {
    *this = state;
    if (begun && motion) {
        motion->prepare(start, end);
    }
}

Variant TweenProperty::evaluate(float progress, int loops) const {
    if (loops > 0 && start.getKind() != Variant::Kind::String) {
        const Variant offset = VariantMath::difference(end, start);
        const auto times = static_cast<float>(loops);
        const Variant shiftedStart = VariantMath::add(start, offset, times);
        const Variant shiftedEnd = VariantMath::add(end, offset, times);
        return motion ? motion->evaluate(shiftedStart, shiftedEnd, progress) : VariantMath::mix(shiftedStart, shiftedEnd, progress, interpolation);
    }

    return motion ? motion->evaluate(start, end, progress) : VariantMath::mix(start, end, progress, interpolation);
}

float TweenProperty::getDistance() const {
    return motion ? motion->getDistance(start, end) : VariantMath::distance(start, end, interpolation);
}

} // namespace haylen::core
