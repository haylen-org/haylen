#include "app/MarbleApp.hpp"

#include <memory>
#include <string_view>

#include "app/Launch.hpp"
#include "app/Progress.hpp"
#include "app/Sounds.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/input/ActionMaps.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/platform/System.hpp"
#include "haylen/platform/SystemInfo.hpp"
#include "haylen/ui/Scaling.hpp"
#include "haylen/ui/Ui.hpp"
#include "scenes/MenuScene.hpp"
#include "scenes/PlayScene.hpp"

namespace marble {

using haylen::ui::Ui;

void MarbleApp::configurePlugins(haylen::core::PluginSet& set) {
    set.add(std::make_unique<Progress>());
    set.add(std::make_unique<Sounds>());
}

void MarbleApp::start(haylen::core::Engine& engine) {
    static constexpr std::string_view kActions = "input/actions.json";
    engine.getService<haylen::input::ActionMaps>().getDefault()->load(haylen::core::JsonReader::parse(engine.getPackage().readAssetText(kActions), kActions));

    engine.getService<Sounds>().loadCues();
    loadInterface(engine);
    const Launch launch = Launch::read(engine.getLaunchArguments());
    haylen::core::SceneManager& scenes = engine.getService<haylen::core::SceneManager>();
    if (launch.course) {
        scenes.push(std::make_shared<PlayScene>(*launch.course, launch.checkpoint));
    } else {
        scenes.push(std::make_shared<MenuScene>(0, false));
    }
}

void MarbleApp::loadInterface(haylen::core::Engine& engine) {
    Ui& ui = engine.getService<Ui>();
    ui.setTheme(ui.loadTheme(engine, "ui/theme.json"));

    if (engine.getSystem().getInfo().deviceKind == haylen::platform::SystemInfo::DeviceKind::Tv) {
        haylen::ui::Scaling scaling = ui.getScaling();
        scaling.factor = kTelevisionScale;
        ui.setScaling(scaling);
    }
}

} // namespace marble

std::unique_ptr<haylen::core::Application> haylen::core::Application::create() {
    return std::make_unique<marble::MarbleApp>();
}

void haylen::core::Application::configureProcess(haylen::core::PluginSet&) {}
