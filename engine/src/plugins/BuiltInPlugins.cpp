#include "plugins/BuiltInPlugins.hpp"

#include <memory>

#include "haylen/core/PluginSet.hpp"
#include "haylen/plugins/Animation2DPlugin.hpp"
#include "haylen/plugins/Animation3DPlugin.hpp"
#include "haylen/plugins/DebugPlugin.hpp"
#include "haylen/plugins/Graphics2DPlugin.hpp"
#include "haylen/plugins/Graphics3DPlugin.hpp"
#include "haylen/plugins/HotReloadPlugin.hpp"
#include "haylen/plugins/LocalizationPlugin.hpp"
#include "haylen/plugins/Navigation3DPlugin.hpp"
#include "haylen/plugins/NetPlugin.hpp"
#include "haylen/plugins/Nodes2DPlugin.hpp"
#include "haylen/plugins/Nodes3DPlugin.hpp"
#include "haylen/plugins/Particles2DPlugin.hpp"
#include "haylen/plugins/Physics2DPlugin.hpp"
#include "haylen/plugins/Physics3DPlugin.hpp"
#include "haylen/plugins/PlatformPlugin.hpp"
#include "haylen/plugins/StoragePlugin.hpp"
#include "haylen/plugins/TextPlugin.hpp"
#include "haylen/plugins/UiPlugin.hpp"
#include "haylen/plugins/VideoPlugin.hpp"
#include "platform/Host.hpp"
#include "plugins/AudioPlugin.hpp"
#include "plugins/ContentPlugin.hpp"
#include "plugins/ConversationPlugin.hpp"
#include "plugins/ReturnHoldPlugin.hpp"
#include "plugins/TiledPlugin.hpp"

namespace haylen::plugins {

void BuiltInPlugins::addAll(core::PluginSet& set, platform::Host& host) {
    set.add(std::make_unique<Graphics2DPlugin>());
    set.add(std::make_unique<Graphics3DPlugin>());
    set.add(std::make_unique<ContentPlugin>());
    set.add(std::make_unique<TextPlugin>(host));
    set.add(std::make_unique<Animation2DPlugin>());
    set.add(std::make_unique<Particles2DPlugin>());
    set.add(std::make_unique<AudioPlugin>());
    set.add(std::make_unique<VideoPlugin>(host));
    set.add(std::make_unique<TiledPlugin>());
    set.add(std::make_unique<Nodes2DPlugin>());
    set.add(std::make_unique<Nodes3DPlugin>());
    set.add(std::make_unique<Animation3DPlugin>());
    set.add(std::make_unique<Navigation3DPlugin>());
    set.add(std::make_unique<LocalizationPlugin>());
    set.add(std::make_unique<ConversationPlugin>());
    set.add(std::make_unique<StoragePlugin>());
    set.add(std::make_unique<DebugPlugin>(host.getDevelopmentSession()));
    set.add(std::make_unique<HotReloadPlugin>(host.getDevelopmentSession()));
    set.add(std::make_unique<Physics2DPlugin>());
    set.add(std::make_unique<Physics3DPlugin>());
    set.add(std::make_unique<UiPlugin>());
    set.add(std::make_unique<ReturnHoldPlugin>(host));
    set.add(std::make_unique<NetPlugin>(host.getNetworkRequirement(), host.getBlockedReason()));
    set.add(std::make_unique<PlatformPlugin>());
}

} // namespace haylen::plugins
