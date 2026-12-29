#import "runtime/apple/HaylenDisplay+Runtime.h"

#if !TARGET_OS_OSX

#include <cmath>
#include <optional>
#include <stdexcept>
#include <string>

#include "haylen/core/Log.hpp"
#include "haylen/input/Controls.hpp"
#include "haylen/platform/BoundaryGuard.hpp"
#include "haylen/platform/Displays.hpp"
#include "runtime/Process.hpp"
#import "runtime/apple/DisplayFrames.hpp"
#import "runtime/apple/HaylenDisplayView.h"

using haylen::core::Log;
using haylen::platform::BoundaryGuard;
using haylen::platform::Display;
using haylen::platform::Displays;
using haylen::platform::Event;
using haylen::platform::Process;
using haylen::platform::Theme;

@implementation HaylenDisplay {
    NSString* plugin;
    NSString* title;
    HaylenDisplayView* view;
    CGRect area;
    BOOL areaSet;
    UIUserInterfaceStyle style;
    BOOL shown;
    BOOL added;
}

// The view of the display covers the view of the plugin under its other subviews, and the display joins the engine once its view has a size.
- (instancetype)initWithIdentifier:(NSString*)identifier plugin:(NSString*)owner title:(NSString*)name view:(UIView*)host {
    self = [super init];
    _identifier = [identifier copy];
    plugin = [owner copy];
    title = [name copy];
    shown = YES;
    view = [[HaylenDisplayView alloc] initWithFrame:host.bounds];
    view.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    view.display = self;
    [host insertSubview:view atIndex:0];
    [self layout];
    return self;
}

- (void)dealloc {
    [self remove];
}

+ (void)refreshFrames:(CADisplayLink*)sender {
    BoundaryGuard::run(__func__, [] { Process::getCurrent().getCapabilities().get<haylen::platform::apple::DisplayFrames>().refresh(); });
}

- (void)moveToWindow {
    [self layout];
    BoundaryGuard::run(__func__, [] { Process::getCurrent().getCapabilities().get<haylen::platform::apple::DisplayFrames>().follow(); });
}

- (BOOL)isRemoved {
    return view == nil;
}

- (UIView*)showingView {
    return shown && view.window != nil ? view : nil;
}

- (CGRect)workArea {
    return areaSet ? area : view.bounds;
}

- (void)setWorkArea:(CGRect)value {
    area = value;
    areaSet = YES;
    [self layout];
}

- (UIUserInterfaceStyle)appearance {
    return style;
}

- (void)setAppearance:(UIUserInterfaceStyle)value {
    style = value;
    [self layout];
}

- (BOOL)isForeground {
    return shown;
}

- (void)setForeground:(BOOL)value {
    shown = value;
    BoundaryGuard::run(__func__, [&] { Process::getCurrent().getProvidedDisplays().setForeground(self.identifier.UTF8String, value); });
    BoundaryGuard::run(__func__, [] { Process::getCurrent().getCapabilities().get<haylen::platform::apple::DisplayFrames>().follow(); });
}

// The most frames a second of the screen of the window of the view, or 0 where the platform tells none, as visionOS, which shows windows without screens, or while no window shows the view.
- (float)refreshRate {
#if TARGET_OS_VISION
    return 0.0F;
#else
    return view.window.screen != nil ? static_cast<float>(view.window.screen.maximumFramesPerSecond) : 0.0F;
#endif
}

// The display tells the engine the size of its view in points and in the pixels of its screen, which the Metal layer draws in.
- (void)layout {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        // The scale of the view is known once a window shows it, which lays the view out again.
        const CGFloat scale = view.traitCollection.displayScale;
        if (view == nil || view.bounds.size.width <= 0 || view.bounds.size.height <= 0 || scale <= 0) {
            return;
        }

        view.contentScaleFactor = scale;
        const CGRect bounds = view.bounds;
        const CGRect free = self.workArea;
        Display display{.id = self.identifier.UTF8String, .name = title.UTF8String, .bounds = {0.0F, 0.0F, static_cast<float>(bounds.size.width), static_cast<float>(bounds.size.height)}, .workArea = {static_cast<float>(free.origin.x), static_cast<float>(free.origin.y), static_cast<float>(free.size.width), static_cast<float>(free.size.height)}, .pixelDensity = static_cast<float>(scale)};
        display.plugin = plugin.UTF8String;
        display.refreshRate = [self refreshRate];
        if (style != UIUserInterfaceStyleUnspecified) {
            display.appearance = style == UIUserInterfaceStyleDark ? Theme::Dark : Theme::Light;
        }

        const int width = static_cast<int>(std::lround(bounds.size.width * scale));
        const int height = static_cast<int>(std::lround(bounds.size.height * scale));
        const haylen::gpu::Surface::Size size{.width = width, .height = height, .windowWidth = width, .windowHeight = height};
        if (added) {
            Process::getCurrent().getProvidedDisplays().update(std::move(display), size);
            return;
        }

        haylen::gpu::Surface surface;
        surface.kind = haylen::gpu::SurfaceKind::MetalLayer;
        surface.layer = (__bridge void*)view.layer;
        surface.size = size;
        Process::getCurrent().getProvidedDisplays().add(std::move(display), surface);
        added = YES;
        Process::getCurrent().getProvidedDisplays().setForeground(self.identifier.UTF8String, shown);
    });
    // clang-format on

    if (added) {
        BoundaryGuard::run(__func__, [self] { Process::getCurrent().getCapabilities().get<haylen::platform::apple::DisplayFrames>().add(self); });
    }
}

- (void)postScroll:(CGPoint)translation phase:(HaylenScrollPhase)phase {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        Event event{.type = Event::Type::MouseScroll, .scroll = {static_cast<float>(translation.x), static_cast<float>(translation.y)}, .preciseScroll = true};
        switch (phase) {
        case HaylenScrollPhaseBegan:
            event.scrollPhase = Event::ScrollPhase::Began;
            break;
        case HaylenScrollPhaseChanged:
            event.scrollPhase = Event::ScrollPhase::Changed;
            break;
        case HaylenScrollPhaseEnded:
            event.scrollPhase = Event::ScrollPhase::Ended;
            break;
        case HaylenScrollPhaseMomentum:
            event.scrollPhase = Event::ScrollPhase::Momentum;
            break;
        case HaylenScrollPhaseNone:
            break;
        }

        Process::getCurrent().getProvidedDisplays().postInput(self.identifier.UTF8String, std::move(event));
    });
    // clang-format on
}

- (void)postKey:(NSString*)key pressed:(BOOL)pressed {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        const std::optional<haylen::input::Key> found = haylen::core::EnumNames<haylen::input::Key>::fromName(key.UTF8String);
        if (!found) {
            throw std::invalid_argument("The key \"" + std::string(key.UTF8String) + "\" of the display \"" + std::string(self.identifier.UTF8String) + "\" is no key of the engine. Name a key as the scripts name it, such as \"up\" or \"enter\".");
        }

        Process::getCurrent().getProvidedDisplays().postInput(self.identifier.UTF8String, {.type = pressed ? Event::Type::KeyDown : Event::Type::KeyUp, .key = *found});
    });
    // clang-format on
}

- (void)remove {
    if (view == nil) {
        return;
    }

    [view removeFromSuperview];
    view.display = nil;
    view = nil;
    BoundaryGuard::run(__func__, [self] { Process::getCurrent().getCapabilities().get<haylen::platform::apple::DisplayFrames>().remove(self); });
    BoundaryGuard::run(__func__, [&] { Process::getCurrent().getProvidedDisplays().remove(self.identifier.UTF8String); });
}

@end

#endif
