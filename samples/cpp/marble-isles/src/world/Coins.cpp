#include "world/Coins.hpp"

#include <algorithm>
#include <cmath>

#include "haylen/math/Quat.hpp"

namespace marble {

using haylen::math::Mat4;
using haylen::math::Quat;
using haylen::math::Vec3;

Coins::Coins(Stage& owner, std::vector<Vec3> where) : stage(owner), transforms(where.size()) {
    coins.reserve(where.size());
    for (const Vec3 position : where) {
        coins.push_back({.position = position});
    }

    update(0.0F);
    copies = stage.addCopies(stage.loadModel("models/still/coin"), transforms);
}

const std::vector<Vec3>& Coins::take(Vec3 marble) {
    reached.clear();
    for (Coin& coin : coins) {
        if (!coin.taken && Vec3::distance(coin.position, marble) < kReach) {
            coin.taken = true;
            reached.push_back(coin.position);
        }
    }

    return reached;
}

void Coins::update(float seconds) {
    time += seconds;
    for (std::size_t index = 0; index < coins.size(); ++index) {
        Coin& coin = coins[index];
        coin.gone += coin.taken ? seconds : 0.0F;
        const float left = std::max(1.0F - coin.gone / kVanish, 0.0F);
        const float phase = time * 2.6F - static_cast<float>(index) * 0.35F;
        const Vec3 lift{0.0F, 0.06F * std::sin(phase) + (1.0F - left) * 0.8F, 0.0F};
        transforms[index] = Mat4::compose(coin.position + lift, Quat::fromAxisAngle(Vec3::up(), phase + (1.0F - left) * 9.0F), Vec3{left, left, left});
    }

    if (copies.isValid()) {
        stage.getView()->setBatch(copies, transforms);
    }
}

} // namespace marble
