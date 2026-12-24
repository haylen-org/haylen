#import "runtime/apple/HaylenPluginContext+Runtime.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/core/Log.hpp"
#include "haylen/platform/BoundaryGuard.hpp"
#include "haylen/platform/PluginStreams.hpp"
#include "runtime/NativeWindow.hpp"
#include "runtime/Process.hpp"
#import "runtime/apple/Bridge.hpp"
#import "runtime/apple/HaylenAudioStream+Runtime.h"
#import "runtime/apple/HaylenConnection+Runtime.h"
#import "runtime/apple/HaylenOverlay+Runtime.h"
#import "runtime/apple/HaylenRequirements+Runtime.h"
#import "runtime/apple/HaylenVideoStream+Runtime.h"
#import "runtime/apple/HaylenViews+Runtime.h"
#import "runtime/apple/Screens.hpp"

#if !TARGET_OS_OSX
#import "runtime/apple/HaylenBackgroundTask+Runtime.h"
#import "runtime/apple/HaylenDisplay+Runtime.h"
#import "runtime/apple/HaylenEngineHold+Runtime.h"
#import "runtime/apple/Presenter.hpp"
#endif

using haylen::core::Log;
using haylen::platform::AudioStream;
using haylen::platform::BoundaryGuard;
using haylen::platform::PluginStreams;
using haylen::platform::Process;
using haylen::platform::VideoStream;

@interface HaylenPluginContext ()

@property(nonatomic, readwrite, copy) NSString* identifier;
@property(nonatomic, readwrite, copy) NSDictionary<NSString*, id>* parameters;
@property(nonatomic, readwrite) HaylenOverlay* overlay;
@property(nonatomic, readwrite) HaylenRequirements* requirements;
@property(nonatomic, readwrite) HaylenViews* views;

@end

@implementation HaylenPluginContext {
    NSInteger covers;
    std::shared_ptr<haylen::platform::apple::Bridge> bridge;

#if !TARGET_OS_OSX
    // The displays of the plugin by their ids, each for as long as the plugin keeps it.
    NSMapTable<NSString*, HaylenDisplay*>* displays;
#endif
}

@synthesize identifier;
@synthesize parameters;
@synthesize overlay;
@synthesize requirements;
@synthesize views;

- (instancetype)initWithIdentifier:(NSString*)plugin parameters:(NSDictionary<NSString*, id>*)values overlayLayer:(HaylenOverlayLayer*)layer bridge:(std::shared_ptr<haylen::platform::apple::Bridge>)handlers {
    self = [super init];
    bridge = std::move(handlers);
    self.identifier = plugin;
    self.parameters = values;
    self.overlay = [[HaylenOverlay alloc] initWithIdentifier:plugin layer:layer];
    self.requirements = [[HaylenRequirements alloc] initWithOwner:[NSString stringWithFormat:@"The plugin \"%@\"", plugin]];
    self.views = [[HaylenViews alloc] initWithPlugin:plugin];
#if !TARGET_OS_OSX
    displays = [NSMapTable strongToWeakObjectsMapTable];
#endif
    return self;
}

#if TARGET_OS_OSX
- (NSWindow*)window {
    return haylen::platform::NativeWindow::isOpen() ? (__bridge NSWindow*)haylen::platform::NativeWindow::getHandle() : nil;
}
#else
- (UIViewController*)viewController {
    return haylen::platform::apple::Presenter::getTopmost();
}

- (UIWindow*)window {
    return haylen::platform::NativeWindow::isOpen() ? (__bridge UIWindow*)haylen::platform::NativeWindow::getHandle() : nil;
}

- (UIWindowScene*)windowScene {
    return self.window.windowScene;
}
#endif

// The blocks take the names, the kept handler and the bridge outside the guard, since a block made inside a lambda would keep the references of the lambda, which are gone once the method returns.
- (HaylenConnection*)addHandler:(NSString*)method handler:(HaylenHandler)handler {
    NSString* name = [self qualify:method];
    const std::shared_ptr<haylen::platform::apple::Bridge> handlers = bridge;
    HaylenHandler kept = BoundaryGuard::run(__func__, nil, [&] { return handlers->addHandler(name, handler); });
    return [[HaylenConnection alloc] initWithAction:^{ handlers->removeHandler(name, kept); }];
}

// The name of an event of the engine takes no id of the plugin, and a listener that the guard could not add is a connection that removes nothing.
- (HaylenConnection*)on:(NSString*)event handler:(HaylenListener)handler {
    const std::shared_ptr<haylen::platform::apple::Bridge> listeners = bridge;
    const std::optional<std::uint64_t> listener = BoundaryGuard::run(__func__, std::optional<std::uint64_t>(), [&] { return std::optional<std::uint64_t>(listeners->addListener(event, handler)); });
    if (!listener) {
        return [[HaylenConnection alloc] initWithAction:^{}];
    }

    const std::uint64_t added = *listener;
    return [[HaylenConnection alloc] initWithAction:^{ BoundaryGuard::run("-[HaylenConnection disconnect]", [&] { listeners->removeListener(added); }); }];
}

- (HaylenConnection*)addScreen:(NSString*)name opener:(HaylenScreenOpener)opener {
    NSString* key = [self qualify:name];
    HaylenScreenOpener kept = BoundaryGuard::run(__func__, nil, [&] { return Process::getCurrent().getCapabilities().get<haylen::platform::apple::Screens>().addOpener(key, opener); });
    return [[HaylenConnection alloc] initWithAction:^{ Process::getCurrent().getCapabilities().get<haylen::platform::apple::Screens>().removeOpener(key, kept); }];
}

- (HaylenVideoStream*)openVideoStream:(NSString*)name options:(HaylenVideoStreamOptions*)options {
    // clang-format off
    return BoundaryGuard::run(__func__, nil, [&]() -> HaylenVideoStream* {
        if (options.format != HaylenVideoStreamFormatRGBA8 && options.format != HaylenVideoStreamFormatBGRA8) {
            throw std::invalid_argument("A video stream takes the format \"HaylenVideoStreamFormatRGBA8\" or \"HaylenVideoStreamFormatBGRA8\".");
        }

        if (!std::in_range<int>(options.width) || !std::in_range<int>(options.height)) {
            throw std::invalid_argument("The width and the height of a video stream fit a 32-bit integer.");
        }

        const VideoStream::Format pixels = options.format == HaylenVideoStreamFormatRGBA8 ? VideoStream::Format::Rgba8 : VideoStream::Format::Bgra8;
        return [[HaylenVideoStream alloc] initWithStream:Process::getCurrent().getPluginStreams().openVideo(self.identifier.UTF8String, name.UTF8String, pixels, static_cast<int>(options.width), static_cast<int>(options.height))];
    });
    // clang-format on
}

#if !TARGET_OS_OSX
- (HaylenEngineHold*)holdEngine:(NSString*)reason {
    return [[HaylenEngineHold alloc] initWithReason:reason];
}

- (HaylenBackgroundTask*)startBackgroundTask:(NSString*)name seconds:(double)seconds finish:(void (^)(BOOL succeeded))finish {
    return [[HaylenBackgroundTask alloc] initWithName:name seconds:seconds finish:finish];
}

- (HaylenDisplay*)addDisplay:(NSString*)name title:(NSString*)title view:(UIView*)view {
    // clang-format off
    return BoundaryGuard::run(__func__, nil, [&]() -> HaylenDisplay* {
        if (name.length == 0) {
            throw std::invalid_argument("A display of the plugin \"" + std::string(self.identifier.UTF8String) + "\" needs a name.");
        }

        NSString* full = [NSString stringWithFormat:@"%@.%@", self.identifier, name];
        HaylenDisplay* former = [displays objectForKey:full];
        if (former != nil && !former.isRemoved) {
            throw std::invalid_argument("The display \"" + std::string(full.UTF8String) + "\" exists already. Remove it before adding it again.");
        }

        HaylenDisplay* display = [[HaylenDisplay alloc] initWithIdentifier:full plugin:self.identifier title:title view:view];
        [displays setObject:display forKey:full];
        return display;
    });
    // clang-format on
}
#endif

- (HaylenAudioStream*)openAudioStream:(NSString*)name options:(HaylenAudioStreamOptions*)options {
    // clang-format off
    return BoundaryGuard::run(__func__, nil, [&]() -> HaylenAudioStream* {
        if (options.format != HaylenAudioStreamFormatFloat32 && options.format != HaylenAudioStreamFormatInt16) {
            throw std::invalid_argument("An audio stream takes the format \"HaylenAudioStreamFormatFloat32\" or \"HaylenAudioStreamFormatInt16\".");
        }

        if (options.sampleRate < 1 || options.channels < 1 || options.capacity < 1 || !std::in_range<std::uint32_t>(options.sampleRate) || !std::in_range<std::uint32_t>(options.channels)) {
            throw std::invalid_argument("An audio stream needs a sample rate, channels and room for at least one frame.");
        }

        const AudioStream::Format samples = options.format == HaylenAudioStreamFormatFloat32 ? AudioStream::Format::Float32 : AudioStream::Format::Int16;
        return [[HaylenAudioStream alloc] initWithStream:Process::getCurrent().getPluginStreams().openAudio(self.identifier.UTF8String, name.UTF8String, static_cast<std::uint32_t>(options.sampleRate), static_cast<std::uint32_t>(options.channels), samples, static_cast<std::size_t>(options.capacity))];
    });
    // clang-format on
}

- (void)emit:(NSString*)event payload:(id)payload options:(HaylenEmitOptions)options {
    const haylen::platform::Bridge::EmitOptions emitted{.retain = (options & HaylenEmitOptionRetain) != 0, .batched = (options & HaylenEmitOptionBatched) != 0};
    NSString* name = [self qualify:event];
    BoundaryGuard::run(__func__, [&] { haylen::platform::apple::Bridge::emit(name, payload, emitted); });
}

- (void)coverApp {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        @synchronized(self) {
            ++covers;
        }

        Process::getCurrent().getNativeOverlays().coverApp();
    });
    // clang-format on
}

- (void)uncoverApp {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        @synchronized(self) {
            if (covers == 0) {
                Log::error("The plugin \"{}\" uncovered the app without covering it first.", self.identifier.UTF8String);
                return;
            }

            --covers;
        }

        Process::getCurrent().getNativeOverlays().uncoverApp();
    });
    // clang-format on
}

- (void)closeCovers {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        NSInteger open = 0;
        @synchronized(self) {
            open = covers;
            covers = 0;
        }

        for (NSInteger index = 0; index < open; ++index) {
            Process::getCurrent().getNativeOverlays().uncoverApp();
        }
    });
    // clang-format on
}

- (NSString*)qualify:(NSString*)name {
    return [NSString stringWithFormat:@"%@.%@", self.identifier, name];
}

@end
