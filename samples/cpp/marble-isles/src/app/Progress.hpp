#pragma once

#include <optional>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "play/Run.hpp"

namespace marble {

// What the player reached on every course, kept in the preferences of the app. It is a plugin of the app, so every scene finds it as a service of the engine.
class Progress final : public haylen::core::Plugin {
  public:
    static constexpr std::string_view kService = "marble.progress.Progress";

    // The best of a course: each star stays once a run earned it, and the time is that of the fastest run.
    struct Best {
        bool finished = false;
        bool everyCoin = false;
        bool fast = false;
        std::optional<float> time;

        [[nodiscard]] int getStars() const noexcept {
            return static_cast<int>(finished) + static_cast<int>(everyCoin) + static_cast<int>(fast);
        }
    };

    void define(haylen::core::PluginDefinition& definition) override;
    void start(haylen::core::Engine& engine) override;

    [[nodiscard]] Best getBest(std::string_view course) const;

    // Adds a finished run to the best of its course, and returns whether it is the fastest one.
    bool add(std::string_view course, const Run& run);

  private:
    HaylenObject storageObject{};
    haylen::core::Engine* app = nullptr;
};

} // namespace marble
