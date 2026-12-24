// The screens of macOS: a sheet of the window of the app, which AppKit shows over it and which keeps the events of the mouse and the keyboard from the app while it shows. The frame thread of the app is the main thread of AppKit, so the sheet opens and ends there.

#import <AppKit/AppKit.h>

#include "NativeDemoScreen.hpp"

#include <cstdint>
#include <utility>

// The sheet of the screen that shows, which ends the screen once through the engine and then lets go of its place in the record of the screen that shows.
@interface NativeDemoSheet : NSObject

@property(nonatomic) native_demo_plugin::NativeDemoScreen::Showing* showing;
@property(nonatomic) uint64_t screen;
@property(nonatomic, strong) NSWindow* parent;
@property(nonatomic, strong) NSWindow* sheet;

- (instancetype)initWithContent:(native_demo_plugin::NativeDemoScreen::Content)content services:(const native_demo_plugin::NativeDemoServices&)services;
- (void)endWithResult:(const std::string&)json ok:(int)ok;

@end

namespace native_demo_plugin {

struct NativeDemoScreen::Showing {
    NativeDemoSheet* sheet = nil;
};

} // namespace native_demo_plugin

@implementation NativeDemoSheet {
    native_demo_plugin::NativeDemoScreen::Content content;
    native_demo_plugin::NativeDemoServices services;
}

- (instancetype)initWithContent:(native_demo_plugin::NativeDemoScreen::Content)given services:(const native_demo_plugin::NativeDemoServices&)found {
    self = [super init];
    if (self != nil) {
        content = std::move(given);
        services = found;
    }
    return self;
}

- (void)confirm:(id)sender {
    if (content.onConfirm) {
        content.onConfirm();
    }
    [self endWithResult:content.confirmed ok:1];
}

- (void)decline:(id)sender {
    if (content.declined) {
        [self endWithResult:*content.declined ok:1];
        return;
    }
    [self endWithResult:content.closed ok:0];
}

- (void)close:(id)sender {
    [self endWithResult:content.closed ok:0];
}

// The record of the screen that shows holds the only reference to the sheet, so it lets go last, once nothing reads the sheet anymore.
- (void)endWithResult:(const std::string&)json ok:(int)ok {
    if (self.showing->sheet != self) {
        return;
    }
    [self.parent endSheet:self.sheet];
    services.finishScreen(self.screen, ok != 0, json);
    self.showing->sheet = nil;
}

@end

namespace native_demo_plugin {

NativeDemoScreen::NativeDemoScreen() : showing(std::make_unique<Showing>()) {}

NativeDemoScreen::~NativeDemoScreen() = default;

void NativeDemoScreen::open(const NativeDemoServices& services, std::uint64_t screen, Content content) {
    const HaylenPlatformNativeHandlesHandles window = services.getWindow();
    if (window.system != HAYLEN_PLATFORM_NATIVE_HANDLES_SYSTEM_APP_KIT) {
        services.finishScreen(screen, false, R"({"message":"The app has no window yet.","code":"noWindow"})");
        return;
    }

    NSString* title = @(content.title.c_str());
    NSString* question = @(content.question.c_str());
    NSString* confirmLabel = @(content.confirmLabel.c_str());
    NSString* declineLabel = content.declineLabel ? @(content.declineLabel->c_str()) : nil;
    NativeDemoSheet* sheet = [[NativeDemoSheet alloc] initWithContent:std::move(content) services:services];
    sheet.showing = showing.get();
    sheet.screen = screen;
    sheet.parent = (__bridge NSWindow*)reinterpret_cast<void*>(static_cast<std::uintptr_t>(window.window));
    sheet.sheet = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 440, 200) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];

    NSTextField* heading = [NSTextField labelWithString:title];
    heading.font = [NSFont boldSystemFontOfSize:20];
    NSTextField* detail = [NSTextField wrappingLabelWithString:question];
    NSButton* close = [NSButton buttonWithTitle:@"Close" target:sheet action:@selector(close:)];
    close.keyEquivalent = @"\x1b";
    NSMutableArray<NSView*>* buttons = [NSMutableArray arrayWithObject:close];
    if (declineLabel != nil) {
        [buttons addObject:[NSButton buttonWithTitle:declineLabel target:sheet action:@selector(decline:)]];
    }
    NSButton* confirm = [NSButton buttonWithTitle:confirmLabel target:sheet action:@selector(confirm:)];
    confirm.keyEquivalent = @"\r";
    [buttons addObject:confirm];
    NSStackView* column = [NSStackView stackViewWithViews:@[ heading, detail, [NSStackView stackViewWithViews:buttons] ]];
    column.orientation = NSUserInterfaceLayoutOrientationVertical;
    column.spacing = 16;
    column.edgeInsets = NSEdgeInsetsMake(24, 24, 24, 24);
    sheet.sheet.contentView = column;

    showing->sheet = sheet;
    [sheet.parent beginSheet:sheet.sheet completionHandler:nil];
}

void NativeDemoScreen::cancel(std::uint64_t screen) {
    if (showing->sheet != nil && showing->sheet.screen == screen) {
        close();
    }
}

void NativeDemoScreen::close() {
    [showing->sheet endWithResult:R"({"message":"The app gave the screen up.","code":"cancelled"})" ok:0];
}

} // namespace native_demo_plugin
