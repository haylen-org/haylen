#include "haylen/core/SceneLoad.hpp"

#include <algorithm>
#include <iterator>
#include <numeric>
#include <stdexcept>
#include <utility>

#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"

namespace haylen::core {

SceneLoad::Deferral::~Deferral() {
    drop();
}

SceneLoad::Deferral::Deferral(Deferral&& other) noexcept : load(std::exchange(other.load, {})) {}

SceneLoad::Deferral& SceneLoad::Deferral::operator=(Deferral&& other) noexcept {
    if (this != &other) {
        drop();
        load = std::exchange(other.load, {});
    }

    return *this;
}

void SceneLoad::Deferral::complete() {
    if (const std::shared_ptr<SceneLoad> target = std::exchange(load, {}).lock()) {
        target->release();
    }
}

void SceneLoad::Deferral::fail(const core::AppError& failure) {
    if (const std::shared_ptr<SceneLoad> target = std::exchange(load, {}).lock()) {
        target->fail(failure);
    }
}

void SceneLoad::Deferral::drop() {
    if (const std::shared_ptr<SceneLoad> target = std::exchange(load, {}).lock()) {
        target->drop();
    }
}

SceneLoad::SceneLoad(Engine& owner, Variant value) : engine(owner), parameters(std::move(value)) {}

void SceneLoad::setProgress(float value, std::string text) {
    if (!(value >= 0.0F && value <= 1.0F)) {
        throw std::invalid_argument("A load progress runs from 0 to 1.");
    }

    if (isOver()) {
        return;
    }

    ownProgress = value;
    message = std::move(text);
}

SceneLoad::Progress SceneLoad::getProgress() const {
    if (isFinished()) {
        return {.value = 1.0F, .message = message};
    }

    const float sum = std::accumulate(groups.begin(), groups.end(), ownProgress.value_or(0.0F));
    const std::size_t parts = groups.size() + (ownProgress ? 1 : 0);
    return {.value = parts == 0 ? 0.0F : sum / static_cast<float>(parts), .message = message};
}

SceneLoad::Deferral SceneLoad::defer() {
    if (isOver()) {
        throw std::logic_error("The scene load is over.");
    }

    ++pending;
    return Deferral(weak_from_this());
}

void SceneLoad::preload(std::string_view group, PreloadCompletion completion, core::Lifetime owner) {
    completion = owner.guard(std::move(completion));
    auto deferral = std::make_shared<Deferral>(defer());
    const std::size_t part = groups.size();
    groups.push_back(0.0F);

    // A group that unloads while it loads completes with the failure that it unloaded, and when the engine shuts down the asset manager drops its listeners, so the deferral they hold fails the load.
    // clang-format off
    try {
        engine.getAssets().preload(group, [weak = weak_from_this(), part](float fraction) {
            if (const std::shared_ptr<SceneLoad> load = weak.lock(); load && !load->isOver()) {
                load->groups[part] = fraction;
            }
        }, [deferral, name = std::string(group), completion = std::move(completion)](const std::vector<assets::Manager::GroupFailure>& failures) {
            std::vector<std::string> sentences;
            std::ranges::transform(failures, std::back_inserter(sentences), &assets::Manager::GroupFailure::describe);
            const std::optional<core::AppError> failure = describeFailures(name, sentences);
            if (failure) {
                deferral->fail(*failure);
            } else {
                deferral->complete();
            }

            if (completion) {
                completion(failure);
            }
        });
    } catch (...) {
        // A group the manager refuses never started, so the load lets go of it and the reason of the manager reaches the scene instead of a dropped deferral.
        groups.pop_back();
        deferral->complete();
        throw;
    }
    // clang-format on
}

// Every failure is a sentence of its own, so they follow each other as they are.
std::optional<core::AppError> SceneLoad::describeFailures(std::string_view group, const std::vector<std::string>& failures) {
    if (failures.empty()) {
        return std::nullopt;
    }

    std::string text = "The asset group \"" + std::string(group) + "\" could not load:";
    for (const std::string& failure : failures) {
        text += " " + failure;
    }

    return core::AppError(text);
}

void SceneLoad::release() {
    if (isOver()) {
        return;
    }

    --pending;
}

// A failure takes the place of a drop, which it explains, such as the error of a hook that dropped its deferral while it threw.
void SceneLoad::fail(const core::AppError& failure) {
    if (cancelled || (isOver() && !dropped)) {
        return;
    }

    error = failure;
    dropped = false;
}

void SceneLoad::drop() {
    if (isOver()) {
        return;
    }

    error = core::AppError("The scene load was dropped before it finished.");
    dropped = true;
}

void SceneLoad::cancel() noexcept {
    cancelled = true;
}

} // namespace haylen::core
