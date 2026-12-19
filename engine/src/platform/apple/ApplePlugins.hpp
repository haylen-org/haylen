#pragma once

#import "haylen/platform/apple/HaylenPlugin.h"

#include <string>
#include <string_view>
#include <vector>

namespace haylen::platform {

// The native parts of the plugins of the app, which the runtime creates while the app launches from the classes that `haylen-plugins.json` of the app bundle names, in load order, and hands the events of the app on the main thread.
class ApplePlugins final {
  public:
    // A plugin answers an event that takes a completion handler with bits that join the answers of the other plugins.
    using Answer = void (^)(NSUInteger answer);
    using Ask = void (^)(id<HaylenPlugin> plugin, Answer answer);
    using Done = void (^)(NSUInteger answers);

    // Creates the class of every plugin that `haylen-plugins.json` lists with a class, with the parameters of the plugin, and loads it with its context, while a class that the app lacks is logged with what the project lacks. The scenes that the list gives the plugins join the scenes that UIKit connects.
    static void load();

    // The ids of the loaded plugins, which run their native part.
    [[nodiscard]] static std::vector<std::string> getIds();

    // The loaded plugins that implement a method, in load order.
    [[nodiscard]] static NSArray<id<HaylenPlugin>>* getPlugins(SEL selector);

    // Asks every plugin that implements the method, passing each an answer of its own, and calls done once with the union of the answers after the last plugin answered, or at once with none when no plugin implements it. A second answer of a plugin is ignored.
    static void join(SEL selector, Done done, Ask ask);

    // Hands the JSON report of an error that stopped the app to every plugin that takes app errors, on the main queue.
    static void reportError(std::string_view report);

    // Ends the covers that the plugins left open, when the window of the app goes away.
    static void closeCovers() noexcept;

  private:
    static NSMutableArray<id<HaylenPlugin>>* plugins;
    static NSMutableArray<HaylenPluginContext*>* contexts;
};

} // namespace haylen::platform
