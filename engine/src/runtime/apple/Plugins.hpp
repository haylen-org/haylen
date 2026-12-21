#pragma once

#import "haylen/platform/apple/HaylenPlugin.h"
#import "runtime/apple/Bridge.hpp"
#import "runtime/apple/HaylenOverlayLayer.h"
#import "runtime/apple/Notifications.hpp"

#include <TargetConditionals.h>

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#if !TARGET_OS_OSX
#import "runtime/apple/Scenes.hpp"
#endif

namespace haylen::platform::apple {

// The native parts of the plugins of the app, which the runtime creates and starts while the app launches from the classes that `haylen-plugins.json` of the app bundle names, in load order, hands the events of the app on the main thread and stops in the reverse order when the app terminates.
class Plugins final {
  public:
    // A plugin answers an event that takes a completion handler with bits that join the answers of the other plugins.
    using Answer = void (^)(NSUInteger answer);
    using Ask = void (^)(id<HaylenPlugin> plugin, Answer answer);
    using Done = void (^)(NSUInteger answers);

    // The contexts of the plugins add their handlers to the bridge of the process.
    explicit Plugins(std::shared_ptr<Bridge> value);

    // Creates the class of every plugin that `haylen-plugins.json` lists with a class, with the parameters of the plugin, and starts it with its context, while a class that the app lacks is logged with what the project lacks. The scenes that the list gives the plugins join the scenes that UIKit connects.
    void load();

    // The ids of the loaded plugins, which run their native part.
    [[nodiscard]] std::vector<std::string> getIds() const;

    // The loaded plugins that implement a method, in load order.
    [[nodiscard]] NSArray<id<HaylenPlugin>>* getPlugins(SEL selector) const;

    // The loaded plugins of the process that implement a method, for the delegates that UIKit and AppKit make, which reach the plugins through the process. A failure to reach them is an error of the engine, and no plugin hears the event then.
    [[nodiscard]] static NSArray<id<HaylenPlugin>>* answering(SEL selector) noexcept;

    // Asks every plugin that implements the method, passing each an answer of its own, and calls done once with the union of the answers after the last plugin answered, or at once with none when no plugin implements it. A second answer of a plugin is ignored.
    static void join(SEL selector, Done done, Ask ask);

    // Hands the JSON report of an error that stopped the app to every plugin that takes app errors, on the main queue.
    static void reportError(std::string_view report);

    // Ends the covers that the plugins left open, when the window of the app goes away.
    void closeCovers() noexcept;

    // The view over the view of the app that holds the views of the overlays of the plugins.
    [[nodiscard]] HaylenOverlayLayer* getOverlay() const noexcept {
        return overlay;
    }
#if !TARGET_OS_OSX

    // The scenes of roles of the system that the loaded plugins declare.
    [[nodiscard]] Scenes& getScenes() noexcept {
        return scenes;
    }
#endif

  private:
    void stop();

    std::shared_ptr<Bridge> bridge;
    NSMutableArray<id<HaylenPlugin>>* plugins = [NSMutableArray array];
    NSMutableArray<HaylenPluginContext*>* contexts = [NSMutableArray array];
    HaylenOverlayLayer* overlay = [[HaylenOverlayLayer alloc] initWithFrame:CGRectZero];
    Notifications notifications;
#if !TARGET_OS_OSX
    Scenes scenes;
#endif
};

} // namespace haylen::platform::apple
