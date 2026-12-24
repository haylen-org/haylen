#pragma once

#include <memory>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/xr/Xr.hpp"
#include "xr/InlineRuntime.hpp"
#include "xr/SessionsService.hpp"
#include "xr/SimulatorRuntime.hpp"

namespace haylen::xr {

// The built-in plugin `haylen.xr`, which owns the XR of an engine: it provides `xr::Xr` with the registry `haylen.xr.Runtimes` and the service `haylen.xr.Sessions`, adds the runtime `inline` first, the runtime `simulator` in development unless `debug.xrSimulator` of `haylen.json` turns it off, and then the runtime of the platform that `haylen.xr.SystemRuntime` provides, such as WebXR of a browser, and adds the kind `xrButton` to the UI. In the stage `haylen.stage.platform` it moves the sessions of the runtimes `inline` and `simulator`, lets the sessions that ended go and asks for the next frame while a session runs, in `haylen.stage.input` it reads the frame of every running session with its sources of input before the input plugin takes the input, so the app and its action map read the controllers of the frame, and in `haylen.stage.endFrame` it ends the frames that began.
class XrPlugin final : public core::Plugin {
  public:
    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

    void followRuntimes(core::Engine& engine, const core::Plugin::StageContext& context);
    void beginFrames(core::Engine& engine, const core::Plugin::StageContext& context);
    void endFrames(core::Engine& engine, const core::Plugin::StageContext& context);

  private:
    Xr xr;
    SessionsService sessionsService;
    std::unique_ptr<InlineRuntime> inlineRuntime;
    std::unique_ptr<SimulatorRuntime> simulatorRuntime;
    HaylenObject lifetimesObject{};
    HaylenObject systemObject{};
    HaylenObject devicesObject{};
    HaylenObject uiObject{};
    core::Connection button;
    HaylenHandle inlineHandle = 0;
    HaylenHandle simulatorHandle = 0;
    HaylenHandle systemHandle = 0;
};

} // namespace haylen::xr
