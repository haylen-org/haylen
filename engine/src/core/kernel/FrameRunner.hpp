#pragma once

#include <chrono>
#include <cstdint>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenScenes.h"
#include "haylen/core/Engine.hpp"
#include "haylen/platform/Window.hpp"

namespace haylen::core {

struct EngineState;

// Holds the stages of the frames of one engine, which `Engine::frame` runs in order, decides which frames an app that redraws on change updates and draws, and draws the frames.
class FrameRunner final {
  public:
    FrameRunner(Engine& owner, EngineState& engineState);

    // Starts a frame, which draws when the platform can draw it, unless an app that redraws on change skips it.
    void beginFrame(bool canDraw) noexcept;
    void runPlatformStage(double delta);
    void runInputStage(double delta);
    void runEventLoop(double frameSeconds);

    // Decides whether the frame updates, and draws only then, and returns whether it updates.
    [[nodiscard]] bool takeUpdate(bool taking);
    void runPreUpdateStage(double delta);
    void updateApp(double delta);

    // Renders the frame, which the platform then shows, or leaves it to the frame of the app around an embedded app, whose engine calls `finishDrawing` once that frame was submitted.
    void drawFrame();

    // Runs what follows the submission of the frame and records whether it drew the app complete.
    void finishDrawing();

    // Hands the GPU what the app queued for it in a frame that does not draw, or leaves it to the frame of the app around an embedded app, whose engine calls `finishWork` once that frame was submitted.
    void submitWork();

    // Answers the reads and hands the GPU device the programs that decoded, after a frame of the GPU.
    void finishWork();

    // Runs the hooks of the end of the frame, which a frame that draws runs in `finishDrawing`, before it records whether it is complete.
    void runEndFrameStage();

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
    [[nodiscard]] HaylenStageContext makeStageContext(double delta, double step, const HaylenScenesViewsView* view) const noexcept;
    [[nodiscard]] bool takeRedraw();
    [[nodiscard]] bool isRedrawNeeded() const;
    void render();
    void renderViews();
    [[nodiscard]] bool checkFrameComplete() const;

    Engine& engine;
    EngineState& state;

    Engine::EventLoopPoll loopPoll;
    // Whether the current frame draws the app, which it decides before the plugins begin it, and whether a frame updated while the window system took no frame, which the first frame that it takes again draws.
    bool drawing = false;
    bool drawMissed = false;

    // When the app updates and draws, whether something asked for the next frame of an app that redraws on change, how many frames it still draws to settle after the last frame that a change needed, and how many events had reached a listener of the event bus when the frame before decided.
    platform::Window::Redraw redraw;
    bool redrawRequested = true;
    int settleFrames = 0;
    std::uint64_t heardEvents = 0;

    // The one view of a frame without a provider of `haylen.scenes.Views`, which renders onto the screen.
    static constexpr HaylenScenesViewsView kSingleView{.header = {.type = HAYLEN_SCENES_VIEWS_VIEW_TYPE, .flags = 0, .next = nullptr}, .index = 0, .current = true, .effect = false};

    // Whether the frame that rendered last drew the app complete, which no frame did before the first one rendered.
    bool frameComplete = false;
};

} // namespace haylen::core
