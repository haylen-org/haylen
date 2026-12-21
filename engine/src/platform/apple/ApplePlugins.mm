#import "platform/apple/ApplePlugins.hpp"

#include <exception>
#include <string>
#include <vector>

#include "haylen/core/Log.hpp"
#include "platform/BoundaryGuard.hpp"
#include "platform/Process.hpp"
#import "platform/apple/AppleBridge.hpp"
#import "platform/apple/ApplePluginList.hpp"
#import "platform/apple/HaylenPluginContext+Runtime.h"

namespace haylen::platform {

void ApplePlugins::load() {
    std::vector<ApplePluginList::Plugin> listedPlugins;
    try {
        listedPlugins = ApplePluginList::read(NSBundle.mainBundle.resourcePath.UTF8String);
    } catch (const std::exception& error) {
        core::Log::error("The native parts of the plugins do not run, because the plugins of the app could not be read. {}", error.what());
        return;
    }

    for (const ApplePluginList::Plugin& listed : listedPlugins) {
#if !TARGET_OS_OSX
        scenes.add(listed.id, listed.scenes);
#endif
        if (!listed.className) {
            continue;
        }

        const char* name = listed.className->c_str();
        Class type = NSClassFromString(@(name));
        if (type == nil) {
            core::Log::error("The class \"{}\" of the plugin \"{}\" is missing from the app, so the plugin runs without its native part. The \"sources\" of the Apple part of the plugin do not define it, or a Swift class of them names itself without \"@objc({})\".", name, listed.id, name);
            continue;
        }

        if (![type conformsToProtocol:@protocol(HaylenPlugin)]) {
            core::Log::error("The class \"{}\" of the plugin \"{}\" does not conform to the \"HaylenPlugin\" protocol, so the plugin runs without its native part.", name, listed.id);
            continue;
        }

        id<HaylenPlugin> plugin = [[type alloc] init];
        HaylenPluginContext* context = [[HaylenPluginContext alloc] initWithIdentifier:@(listed.id.c_str()) parameters:AppleBridge::fromJson(listed.parameters.dump()) overlayLayer:overlay];
        [plugins addObject:plugin];
        [contexts addObject:context];
        [plugin loadWithContext:context];
    }
}

std::vector<std::string> ApplePlugins::getIds() const {
    std::vector<std::string> ids;
    for (HaylenPluginContext* context in contexts) {
        ids.emplace_back(context.identifier.UTF8String);
    }

    return ids;
}

NSArray<id<HaylenPlugin>>* ApplePlugins::answering(SEL selector) noexcept {
    return BoundaryGuard::run("the plugins that answer an event of the app", @[], [selector] { return Process::getCurrent().getCapabilities().get<ApplePlugins>().getPlugins(selector); });
}

NSArray<id<HaylenPlugin>>* ApplePlugins::getPlugins(SEL selector) const {
    NSMutableArray<id<HaylenPlugin>>* found = [NSMutableArray array];
    for (id<HaylenPlugin> plugin in plugins) {
        if ([plugin respondsToSelector:selector]) {
            [found addObject:plugin];
        }
    }

    return found;
}

// The answers may come from any thread, so the lock guards the count and the union.
void ApplePlugins::join(SEL selector, Done done, Ask ask) {
    NSArray<id<HaylenPlugin>>* asked = answering(selector);
    if (asked.count == 0) {
        done(0);
        return;
    }

    NSObject* lock = [[NSObject alloc] init];
    __block NSUInteger pending = asked.count;
    __block NSUInteger answers = 0;
    for (id<HaylenPlugin> plugin in asked) {
        __block BOOL answered = NO;
        ask(plugin, ^(NSUInteger answer) {
          BOOL last = NO;
          @synchronized(lock) {
              if (answered) {
                  return;
              }

              answered = YES;
              answers |= answer;
              last = --pending == 0;
          }

          if (last) {
              done(answers);
          }
        });
    }
}

void ApplePlugins::reportError(std::string_view report) {
    NSDictionary<NSString*, id>* error = AppleBridge::fromJson(report);
    dispatch_async(dispatch_get_main_queue(), ^{
      for (id<HaylenPlugin> plugin in answering(@selector(appDidFailWithError:))) {
          [plugin appDidFailWithError:error];
      }
    });
}

void ApplePlugins::closeCovers() noexcept {
    for (HaylenPluginContext* context in contexts) {
        [context closeCovers];
    }
}

} // namespace haylen::platform
