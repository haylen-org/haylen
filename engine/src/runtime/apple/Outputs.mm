#import "runtime/apple/Outputs.hpp"

#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST
#include <cmath>
#include <string>

#include "haylen/platform/Event.hpp"
#include "runtime/NativeWindow.hpp"
#include "runtime/Player.hpp"
#import "runtime/apple/HaylenDisplaySceneDelegate.h"
#import "runtime/apple/HaylenOutputView.h"

namespace haylen::platform::apple {

void Outputs::announce(std::uint32_t number) {
    Player::postEvent({.type = Event::Type::OutputChanged, .output = number});
}

// The scene that UIKit connects for an external display holds the window of its output. A display that only Stage Manager extends to has no such scene.
std::string Outputs::open(std::uint32_t number, std::string_view display, const gpu::Surface& surface) {
    UIWindowScene* found = nil;
    for (UIScene* scene in UIApplication.sharedApplication.connectedScenes) {
        if ([scene.session.role isEqualToString:UIWindowSceneSessionRoleExternalDisplayNonInteractive] && std::string_view(displays->getId(static_cast<UIWindowScene*>(scene).screen).UTF8String) == display) {
            found = static_cast<UIWindowScene*>(scene);
        }
    }

    if (found == nil) {
        return "UIKit shows an output only on an external display whose scene it connected, and the display \"" + std::string(display) + "\" has none.";
    }

    Entry& entry = entries[number];
    entry.scene = found;

    entry.window = static_cast<HaylenDisplaySceneDelegate*>(entry.scene.delegate).window;
    entry.view = [[HaylenOutputView alloc] initWithOutput:number frame:entry.window.bounds];
    entry.view.contentScaleFactor = entry.scene.screen.scale;
    entry.view.backgroundColor = UIColor.blackColor;
    UIViewController* controller = [UIViewController new];
    controller.view = entry.view;
    entry.window.rootViewController = controller;
    nativeViews->attachOutput(number, entry.view);

    entry.report.surface = surface;
    entry.report.surface->kind = gpu::SurfaceKind::MetalLayer;
    entry.report.surface->layer = (__bridge void*)entry.view.layer;
    entry.report.surface->transparent = false;
    resize(number);
    return {};
}

void Outputs::close(std::uint32_t number) {
    const auto found = entries.find(number);
    if (found == entries.end()) {
        return;
    }

    nativeViews->detachOutput(number);
    if (found->second.window != nil) {
        clear(found->second.window);
    }
    entries.erase(found);
}

void Outputs::clear(UIWindow* window) {
    UIViewController* controller = [UIViewController new];
    controller.view.backgroundColor = UIColor.blackColor;
    window.rootViewController = controller;
}

OutputReport Outputs::getReport(std::uint32_t number) {
    const auto found = entries.find(number);
    return found != entries.end() ? found->second.report : OutputReport{.ending = Output::Ending::App};
}

// The drawable covers the view in the pixels of its screen.
void Outputs::resize(std::uint32_t number) {
    const auto found = entries.find(number);
    if (found == entries.end() || !found->second.report.surface) {
        return;
    }

    Entry& entry = found->second;
    const CGFloat scale = entry.view.contentScaleFactor;
    const int width = static_cast<int>(std::lround(entry.view.bounds.size.width * scale));
    const int height = static_cast<int>(std::lround(entry.view.bounds.size.height * scale));
    if (width == entry.report.surface->size.width && height == entry.report.surface->size.height) {
        return;
    }

    entry.report.surface->size = {.width = width, .height = height, .windowWidth = width, .windowHeight = height};
    entry.report.pixelDensity = static_cast<float>(scale);
    announce(number);
}

// A release before iOS 27 connects the scene of an external display without a scene accessory. The registration belongs to the view controller that holds it, which the window of the app keeps while the app restarts.
void Outputs::setAccessory(bool value) {
    if (@available(iOS 27.0, *)) {
        if (value == (accessory != nil)) {
            return;
        }

        if (!value) {
            [accessoryController unregisterSceneAccessory:static_cast<UISceneAccessoryRegistration*>(accessory)];
            accessory = nil;
            accessoryController = nil;
            return;
        }

        UIViewController* controller = ((__bridge UIWindow*)NativeWindow::getHandle()).rootViewController;
        UISceneConfiguration* configuration = [[UISceneConfiguration alloc] initWithName:@"HaylenDisplay" sessionRole:UIWindowSceneSessionRoleExternalDisplayNonInteractive];
        configuration.delegateClass = HaylenDisplaySceneDelegate.class;
        accessory = [controller registerSceneAccessory:[UISceneAccessory externalNonInteractiveSceneAccessoryWithConfiguration:configuration]];
        accessoryController = controller;
    }
}

void Outputs::disconnect(UIScene* scene) {
    for (auto& [number, entry] : entries) {
        if (entry.scene == scene && !entry.report.ending) {
            nativeViews->detachOutput(number);
            entry.window = nil;
            entry.view = nil;
            entry.report = {.ending = Output::Ending::Disconnected};
            announce(number);
        }
    }
}

} // namespace haylen::platform::apple
#endif
