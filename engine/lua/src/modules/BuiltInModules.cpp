#include "modules/BuiltInModules.hpp"

#include <format>
#include <memory>
#include <span>
#include <stdexcept>
#include <string_view>

#include "haylen/lua/AppModules.hpp"
#include "haylen/lua/Modules.hpp"
#include "haylen/lua/modules/AssetsModule.hpp"
#include "modules/AccessibilityModule.hpp"
#include "modules/AiModule.hpp"
#include "modules/Animation2DModule.hpp"
#include "modules/AnimationModule.hpp"
#include "modules/AudioModule.hpp"
#include "modules/BridgeModule.hpp"
#include "modules/CollectionsModule.hpp"
#include "modules/ContentModule.hpp"
#include "modules/ConversationModule.hpp"
#include "modules/CoreModule.hpp"
#include "modules/DebugModule.hpp"
#include "modules/DisplayModule.hpp"
#include "modules/EmbeddedModule.hpp"
#include "modules/EventsModule.hpp"
#include "modules/Graphics2DModule.hpp"
#include "modules/GraphicsModule.hpp"
#include "modules/HotReloadModule.hpp"
#include "modules/InputModule.hpp"
#include "modules/JobsModule.hpp"
#include "modules/Lighting2DModule.hpp"
#include "modules/Lighting3DModule.hpp"
#include "modules/LocalizationModule.hpp"
#include "modules/LogModule.hpp"
#include "modules/MathModule.hpp"
#include "modules/NativeModule.hpp"
#include "modules/NetModule.hpp"
#include "modules/Nodes2DModule.hpp"
#include "modules/Nodes3DModule.hpp"
#include "modules/NodesModule.hpp"
#include "modules/PluginsModule.hpp"
#include "modules/PreferencesModule.hpp"
#include "modules/Procedural2DModule.hpp"
#include "modules/SceneModule.hpp"
#include "modules/SignalModule.hpp"
#include "modules/SnapshotsModule.hpp"
#include "modules/Spatial2DModule.hpp"
#include "modules/Spatial3DModule.hpp"
#include "modules/StagesModule.hpp"
#include "modules/StorageModule.hpp"
#include "modules/SystemModule.hpp"
#include "modules/TextModule.hpp"
#include "modules/TiledModule.hpp"
#include "modules/TimerModule.hpp"
#include "modules/TweenModule.hpp"
#include "modules/TypesModule.hpp"
#include "modules/UiModule.hpp"
#include "modules/VideoModule.hpp"
#include "modules/ViewportModule.hpp"
#include "modules/WindowModule.hpp"
#include "modules/XrModule.hpp"

namespace haylen::lua::modules {

void BuiltInModules::registerAll(Modules& modules, std::span<const AppModules::Entry> linked) {
    for (const AppModules::Entry& entry : linked) {
        if (AppModules::findPlugin(entry.name).empty()) {
            throw std::logic_error(std::format("The program of the app links the Lua module \"{}\", which is no module of an optional plugin of this engine. Build the app again with \"haylen app build\".", entry.name));
        }
    }

    modules.add(std::make_unique<CoreModule>());
    modules.add(std::make_unique<LogModule>());
    modules.add(std::make_unique<ViewportModule>());
    modules.add(std::make_unique<WindowModule>());
    modules.add(std::make_unique<DisplayModule>());
    modules.add(std::make_unique<CollectionsModule>());
    modules.add(std::make_unique<TimerModule>());
    modules.add(std::make_unique<SceneModule>());
    modules.add(std::make_unique<SignalModule>());
    modules.add(std::make_unique<EventsModule>());
    modules.add(std::make_unique<TypesModule>());
    modules.add(std::make_unique<SnapshotsModule>());
    modules.add(std::make_unique<MathModule>());
    modules.add(std::make_unique<TweenModule>());
    modules.add(std::make_unique<AiModule>());
    modules.add(std::make_unique<JobsModule>());
    modules.add(std::make_unique<PluginsModule>());
    modules.add(std::make_unique<StagesModule>());
    modules.add(std::make_unique<InputModule>());
    modules.add(std::make_unique<GraphicsModule>());
    modules.add(std::make_unique<Graphics2DModule>());
    modules.add(std::make_unique<Lighting2DModule>());
    modules.add(std::make_unique<TextModule>());
    modules.add(std::make_unique<AssetsModule>());
    modules.add(std::make_unique<ContentModule>());

    // The modules that add methods to the types of the nodes, such as `haylen.graphics3d`, install after them.
    modules.add(std::make_unique<NodesModule>());
    modules.add(std::make_unique<Nodes2DModule>());
    modules.add(std::make_unique<Nodes3DModule>());
    modules.add(std::make_unique<AnimationModule>());
    modules.add(std::make_unique<Animation2DModule>());
    addLinked(modules, linked, "haylen.particles2d");
    modules.add(std::make_unique<AudioModule>());
    modules.add(std::make_unique<VideoModule>());
    modules.add(std::make_unique<TiledModule>());
    addLinked(modules, linked, "haylen.gltf");
    modules.add(std::make_unique<Lighting3DModule>());
    addLinked(modules, linked, "haylen.graphics3d");
    addLinked(modules, linked, "haylen.animation3d");
    modules.add(std::make_unique<Spatial2DModule>());
    modules.add(std::make_unique<Spatial3DModule>());
    modules.add(std::make_unique<Procedural2DModule>());
    addLinked(modules, linked, "haylen.procedural3d");
    addLinked(modules, linked, "haylen.navigation2d");
    addLinked(modules, linked, "haylen.navigation3d");
    modules.add(std::make_unique<LocalizationModule>());
    modules.add(std::make_unique<ConversationModule>());
    modules.add(std::make_unique<StorageModule>());
    modules.add(std::make_unique<PreferencesModule>());
    modules.add(std::make_unique<DebugModule>());
    modules.add(std::make_unique<HotReloadModule>());
    addLinked(modules, linked, "haylen.physics2d");
    addLinked(modules, linked, "haylen.physics3d");
    addLinked(modules, linked, "haylen.terrain3d");
    addLinked(modules, linked, "haylen.particles3d");
    modules.add(std::make_unique<XrModule>());
    modules.add(std::make_unique<UiModule>());
    modules.add(std::make_unique<NetModule>());
    modules.add(std::make_unique<BridgeModule>());
    modules.add(std::make_unique<EmbeddedModule>());
    modules.add(std::make_unique<SystemModule>());
    modules.add(std::make_unique<AccessibilityModule>());
    modules.add(std::make_unique<NativeModule>());
}

// The Lua module of an optional plugin installs at its place among the modules of the engine only when the program links it.
void BuiltInModules::addLinked(Modules& modules, std::span<const AppModules::Entry> linked, std::string_view name) {
    for (const AppModules::Entry& entry : linked) {
        if (entry.name == name) {
            modules.add(entry.create());
        }
    }
}

} // namespace haylen::lua::modules
