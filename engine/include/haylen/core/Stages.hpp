// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `de659f545f9b26b7f14c341a6688d9d08995d939eeee2583822f87911ba0ce51`.
#pragma once

#include <string_view>

namespace haylen::core {

// The names of the stages that the context `core` describes, which plugins hook in their definitions.
class Stages final {
  public:
    // Runs first in every frame: the covers of native screens, the viewport and the safe area, the news of the window and the devices, the events that plugins of the process published and the replies of the platform.
    static constexpr std::string_view kPlatform = "haylen.stage.platform";

    // Runs in every frame after `platform`: the input of the player reaches the listeners of the input in the order it arrived, then the gamepads, the action map and the gestures update.
    static constexpr std::string_view kInput = "haylen.stage.input";

    // Runs in every frame of an app in the foreground after `input`, also in a frame that an app that redraws on change skips: the start of the app once its holds ended, the assets that finished loading and the event loop of the scheduler.
    static constexpr std::string_view kPreUpdate = "haylen.stage.preUpdate";

    // Runs once for each fixed step that the clock owes, with the seconds of the step, before the scenes take the same step.
    static constexpr std::string_view kFixedUpdate = "haylen.stage.fixedUpdate";

    // Runs once in each frame that updates the app, after the timers and the tweens and before the scenes update.
    static constexpr std::string_view kUpdate = "haylen.stage.update";

    // Runs after the scenes updated, such as for the transforms of nodes that the scenes moved.
    static constexpr std::string_view kLateUpdate = "haylen.stage.lateUpdate";

    // Runs once in each frame that draws, before any view draws, once the views of the frame are known.
    static constexpr std::string_view kPrepareRender = "haylen.stage.prepareRender";

    // Runs once for each view of the frame, after the scenes of the view drew, with the view. A frame has several views during a transition or under a loading view, so a drawing of the current scenes belongs in the view that is current.
    static constexpr std::string_view kRender = "haylen.stage.render";

    // Runs once for each view of the frame, after the interface of its scenes, with the view. An interface of the current scenes belongs in the view that is current, as a drawing does.
    static constexpr std::string_view kUi = "haylen.stage.ui";

    // Runs once in each frame that draws, above every view, the error screen and the status bar.
    static constexpr std::string_view kOverlay = "haylen.stage.overlay";

    // Runs once in each frame that draws, after the frame was submitted to the GPU.
    static constexpr std::string_view kEndFrame = "haylen.stage.endFrame";
};

} // namespace haylen::core
