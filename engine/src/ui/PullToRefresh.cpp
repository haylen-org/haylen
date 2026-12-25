#include "ui/PullToRefresh.hpp"

#include <algorithm>
#include <cmath>

namespace haylen::ui {

void PullToRefresh::setRange(float pullDistance, float restHeight, float ringHeight, float viewLength, bool reducedMotion) noexcept {
    distance = pullDistance;
    rest = restHeight;
    ring = ringHeight;
    view = viewLength;
    reduced = reducedMotion;
}

// A finger that goes back up closes the pull before it scrolls the content.
double PullToRefresh::take(double start, double travel) noexcept {
    const double reach = start - pull + travel;
    pull = std::max(0.0, -reach);
    return std::max(0.0, reach) - start;
}

bool PullToRefresh::release() noexcept {
    const bool reached = pull > 0.0 && pull >= distance;
    releasedShare = getShare();
    gap = getGap();
    releasedGap = gap;
    pull = 0.0;
    velocity = 0.0;
    return reached;
}

void PullToRefresh::update(float seconds, bool refreshing, bool held) noexcept {
    if (refreshing && !working) {
        working = true;
        worked = true;
        shownTime = 0.0F;
    }

    shownTime += seconds;
    if (held) {
        return;
    }

    if (!refreshing && shownTime >= kLeastTime) {
        working = false;
    }

    const double goal = working ? rest : 0.0;
    const double away = gap - goal;
    const double rate = velocity + kSpring * away;
    const double time = seconds;
    const double decay = std::exp(-kSpring * time);
    gap = goal + (away + rate * time) * decay;
    velocity = (rate - kSpring * (away + rate * time)) * decay;
    if (reduced || std::fabs(gap - goal) < kSettleDistance) {
        gap = goal;
        velocity = 0.0;
        worked = working;
    }
}

void PullToRefresh::reset() noexcept {
    pull = 0.0;
    gap = 0.0;
    velocity = 0.0;
    working = false;
    worked = false;
}

float PullToRefresh::getShare() const noexcept {
    return distance > 0.0 ? static_cast<float>(std::min(1.0, pull / distance)) : 1.0F;
}

double PullToRefresh::getGap() const noexcept {
    if (pull <= 0.0 || view <= 0.0) {
        return gap;
    }

    return gap + view * (1.0 - 1.0 / (pull * kElasticity / view + 1.0));
}

PullToRefresh::Ring PullToRefresh::getRing() const noexcept {
    const double room = getGap() - ring;
    if (room <= 0.0) {
        return {};
    }

    const float presence = reduced ? 1.0F : static_cast<float>(std::min(1.0, room / std::max(rest - ring, 1.0)));
    if (working || worked) {
        return {.closed = kTurningShare, .presence = presence, .turning = true};
    }

    const float share = pull > 0.0 ? getShare() : releasedShare * static_cast<float>(releasedGap > 0.0 ? gap / releasedGap : 0.0);
    return {.closed = reduced && share < 1.0F ? kTurningShare : share, .presence = presence};
}

} // namespace haylen::ui
