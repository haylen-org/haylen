#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <string_view>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Scene.hpp"
#include "haylen/ui/Presentation.hpp"
#include "play/ChaseCamera.hpp"
#include "play/Controls.hpp"
#include "play/Run.hpp"
#include "ui/Hud.hpp"
#include "ui/Page.hpp"
#include "world/CourseEvent.hpp"
#include "world/CourseWorld.hpp"

namespace marble {

// A run on a course, from its first roll to the gate.
class PlayScene final : public haylen::core::Scene, public std::enable_shared_from_this<PlayScene> {
  public:
    // Starts at the start of the course, or at one of its checkpoints, counted from 1.
    explicit PlayScene(std::size_t index, std::size_t checkpoint = 0) noexcept : course(index), first(checkpoint) {}

    void load(haylen::core::Engine& owner, haylen::core::SceneLoad& context) override;
    void enter(haylen::core::Engine& owner, const haylen::core::Variant& parameters) override;
    void exit(haylen::core::Engine& owner) override;
    void fixedUpdate(haylen::core::Engine& owner, float seconds) override;
    void update(haylen::core::Engine& owner, float seconds) override;
    void render(haylen::core::Engine& owner) override;

  private:
    // The seconds from a fall to the white cover, and from the gate to the result.
    static constexpr float kFallTime = 0.55F;
    static constexpr float kResultWait = 1.4F;

    // The speed that rolls at full sound.
    static constexpr float kLoudSpeed = 11.0F;

    // Builds the course that the load brought.
    void build(haylen::core::Engine& owner);
    void hear(const CourseEvent& event);
    void takeCoin();
    void moveFall(float seconds);
    void bringBack();
    void endFall();
    void moveResult(float seconds);
    void soundRolling();
    void keepScreenOn(bool value);

    void pauseRun();
    void showResult();
    void choose(std::string_view id);
    void open(const std::shared_ptr<Page>& page, bool dismissible);
    void openSettings();
    void restart(std::size_t next);
    void leave();

    [[nodiscard]] haylen::core::Engine& getEngine() const noexcept {
        return world->getStage().getEngine();
    }
    [[nodiscard]] bool isWaiting() const noexcept;

    std::size_t course = 0;
    std::size_t first = 0;
    std::unique_ptr<CourseWorld> world;
    std::unique_ptr<ChaseCamera> camera;
    std::unique_ptr<Controls> controls;
    std::unique_ptr<Hud> hud;
    std::optional<Run> run;
    std::shared_ptr<haylen::ui::Presentation> dialog;
    haylen::core::Connection screenOn;

    // The seconds since the marble fell or finished, while it did.
    std::optional<float> falling;
    std::optional<float> finished;
    float sinceCoin = 10.0F;
    int coinStreak = 0;
};

} // namespace marble
