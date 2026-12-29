#include "modules/TweenModule.hpp"

#include <algorithm>

#include "core/TweenBinding.hpp"

namespace haylen::lua::modules {

void TweenModule::install(haylen::core::Engine&, lua_State* L) {
    lua::core::TweenBinding::install(L);
}

void TweenModule::keep(const std::shared_ptr<haylen::core::Tween>& tween) {
    if (played.size() >= pruneAt) {
        std::erase_if(played, [](const std::weak_ptr<haylen::core::Tween>& entry) { return entry.expired() || !entry.lock()->isActive(); });
        pruneAt = std::max(kFirstPrune, played.size() * 2);
    }

    played.push_back(tween);
}

// The cancel callbacks run scripts that may play more tweens, so the tweens to cancel are taken first.
void TweenModule::cancelTarget(const haylen::core::Lifetime& target) {
    std::vector<std::shared_ptr<haylen::core::Tween>> alive;
    alive.reserve(played.size());
    for (const std::weak_ptr<haylen::core::Tween>& entry : played) {
        if (std::shared_ptr<haylen::core::Tween> tween = entry.lock(); tween && tween->isActive()) {
            alive.push_back(std::move(tween));
        }
    }

    for (const std::shared_ptr<haylen::core::Tween>& tween : alive) {
        if (tween->isActive()) {
            static_cast<void>(tween->cancelTarget(target));
        }
    }
}

} // namespace haylen::lua::modules
