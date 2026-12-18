#pragma once

#include <array>
#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneView.hpp"
#include "haylen/input/GamepadState.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/Window.hpp"

namespace haylen::core {

struct EngineState;

// Holds the stages of the frames of one engine, which `Engine::frame` runs in order, decides which frames an app that redraws on change updates and draws, and draws the frames.
class FrameRunner final {
  public:
    FrameRunner(Engine& owner, EngineState& engineState);

    // Starts a frame, which draws when the platform can draw it, unless an app that redraws on change skips it.
    void beginFrame(bool canDraw) noexcept;
    void runPlatformStage(float delta);
    void runInputStage(float delta, bool halted, bool hidden);
    void runEventLoop(double frameSeconds);

    // Decides whether the frame updates, and draws only then, and returns whether it updates.
    [[nodiscard]] bool takeUpdate(bool taking);
    void runPreUpdateStage(float delta);
    void updateApp(float delta);

    // Renders the frame, which the platform then shows, and records whether it drew the app complete.
    void drawFrame();

    // Keeps the input of the player for the input stage of the next frame.
    void queueInput(const platform::Event& event);

    void requestRedraw() noexcept;
    void setRedraw(platform::Window::Redraw value) noexcept;
    [[nodiscard]] platform::Window::Redraw getRedraw() const noexcept;
    [[nodiscard]] bool isFrameComplete() const noexcept;
    [[nodiscard]] bool isDrawing() const noexcept;
    [[nodiscard]] const Engine::EventLoopPoll& getEventLoopPoll() const noexcept;

  private:
    // The event loop takes a share of the time of a frame, within bounds, so its tasks and sockets advance every frame without ever holding one up.
    static constexpr double kPollBudgetShare = 0.25;
    static constexpr std::chrono::nanoseconds kMinimumPollBudget = std::chrono::milliseconds(1);
    static constexpr std::chrono::nanoseconds kMaximumPollBudget = std::chrono::milliseconds(8);

    [[nodiscard]] static std::chrono::nanoseconds getPollBudget(double frameSeconds) noexcept;
    [[nodiscard]] HaylenStageContext makeStageContext(float delta, float step, const SceneView* view) const noexcept;
    [[nodiscard]] bool takeRedraw();
    [[nodiscard]] bool isRedrawNeeded() const;
    void publishGamepadChanges();
    void render();
    void renderViews();
    [[nodiscard]] bool checkFrameComplete() const;

    Engine& engine;
    EngineState& state;

    Engine::EventLoopPoll loopPoll;
    std::array<input::GamepadState, input::Input::kMaxGamepads> gamepads{};
    bool gamepadsPolled = false;

    // The gamepads as the app last heard of them, so every change is published once. A connected gamepad keeps its name here so its disconnection can report it.
    std::array<std::optional<std::string>, input::Input::kMaxGamepads> gamepadNames;

    // The input of the player that arrived since the stage `haylen.stage.input` of the last frame, in its order, and the storage that the stage hands to the listeners, which the next frame reuses.
    std::vector<platform::Event> queuedInput;
    std::vector<platform::Event> deliveredInput;

    // Whether the current frame draws the app, which it decides before the plugins begin it, and whether a frame updated while the window system took no frame, which the first frame that it takes again draws.
    bool drawing = false;
    bool drawMissed = false;

    // When the app updates and draws, whether something asked for the next frame of an app that redraws on change, how many frames it still draws to settle after the last frame that a change needed, and how many events had reached a listener of the event bus when the frame before decided.
    platform::Window::Redraw redraw;
    bool redrawRequested = true;
    int settleFrames = 0;
    std::uint64_t heardEvents = 0;

    // The one view of a frame without the scenes plugin.
    SceneView singleView{.scenes = {}, .target = {}, .current = true, .effect = false};

    // Whether the frame that rendered last drew the app complete, which no frame did before the first one rendered.
    bool frameComplete = false;
};

} // namespace haylen::core
