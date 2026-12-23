#import "runtime/apple/NativeViews.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>

#import <QuartzCore/CATransaction.h>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#import "runtime/apple/Bridge.hpp"
#import "runtime/apple/Strings.hpp"

namespace haylen::platform::apple {

// Every Apple platform draws through Metal, whose device draws into any `CAMetalLayer`, so the content of the GUIs over a view goes into a layer right over it.
NativeViewsClient::Stacking NativeViews::getStacking() noexcept {
    return NativeViewsClient::Stacking::Overlays;
}

NativeOverlayClient NativeViews::openOverlay(std::uint32_t output) {
    HaylenNativeViewsLayer* holder = getLayer(output);
    HaylenNativeOverlayView* view = [[HaylenNativeOverlayView alloc] initWithFrame:CGRectZero];
    auto* const overlay = std::make_unique<HostOverlay>(*this, holder, view).release();
    return overlay->getClient();
}

// The host asks the factory of the plugin after the call returns, so a view without a factory reports its failure through its events. UIKit and AppKit draw the views of the system only into the window, so a picture of a view is a view of the `stream` mode, whose frames the plugin draws.
NativeViewClient NativeViews::create(HaylenCallback events, const NativeViewsClient::Options& options) {
    if (options.mode == NativeViewsClient::Mode::Texture) {
        const core::ContractCallback held(events);
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "UIKit and AppKit draw the views of the system only into the window, so Apple platforms show a view as a picture only in the \"stream\" mode, whose frames the plugin draws.");
    }

    HaylenNativeViewsLayer* holder = findLayer(options.output);
    if (holder == nil) {
        const core::ContractCallback held(events);
        throw core::ContractError(HAYLEN_RESULT_FAILED, kWindowMissing);
    }

    NSString* plugin = Strings::toNSString(options.plugin);
    NSString* name = Strings::toNSString(options.view);
    HaylenNativeViewHost* host = [[HaylenNativeViewHost alloc] initWithOptions:options events:events layer:holder];
    [holder addHost:host];
    [host startWithFactory:factories[@[ plugin, name ]] plugin:plugin name:name];
    auto* const view = std::make_unique<HostView>(*this, host).release();
    return view->getClient();
}

HaylenViewFactory NativeViews::addFactory(NSString* plugin, NSString* name, HaylenViewFactory factory) {
    HaylenViewFactory kept = [factory copy];
    factories[@[ plugin, name ]] = kept;
    return kept;
}

void NativeViews::removeFactory(NSString* plugin, NSString* name, HaylenViewFactory factory) {
    NSArray<NSString*>* key = @[ plugin, name ];
    if (factories[key] == factory) {
        [factories removeObjectForKey:key];
    }
}

#if TARGET_OS_OSX
void NativeViews::attach(NSView* content) {
#else
void NativeViews::attach(UIView* content) {
#endif
    [layer attachToView:content];
}

#if TARGET_OS_OSX
void NativeViews::attachOutput(std::uint32_t output, NSView* content) {
#else
void NativeViews::attachOutput(std::uint32_t output, UIView* content) {
#endif
    HaylenNativeViewsLayer* attached = findLayer(output);
    if (attached != nil && attached.content == content) {
        return;
    }

    detachOutput(output);
    HaylenNativeViewsLayer* outputLayer = [[HaylenNativeViewsLayer alloc] initWithFrame:CGRectZero];
    outputLayer.output = YES;
    [outputLayer attachToView:content];
    outputs.push_back({.output = output, .layer = outputLayer});
}

void NativeViews::detachOutput(std::uint32_t output) {
    const auto found = std::ranges::find(outputs, output, &OutputLayer::output);
    if (found == outputs.end()) {
        return;
    }

    HaylenNativeViewsLayer* closing = found->layer;
    outputs.erase(found);
    for (HaylenNativeViewHost* host in [closing allHosts]) {
        [host closeWithOutput];
    }

    [closing removeFromSuperview];
}

HaylenNativeViewsLayer* NativeViews::findLayer(std::uint32_t output) const noexcept {
    if (output == 0) {
        return layer;
    }

    const auto found = std::ranges::find(outputs, output, &OutputLayer::output);
    return found != outputs.end() ? found->layer : nil;
}

HaylenNativeViewsLayer* NativeViews::getLayer(std::uint32_t output) const {
    HaylenNativeViewsLayer* found = findLayer(output);
    if (found == nil) {
        throw core::ContractError(HAYLEN_RESULT_FAILED, kWindowMissing);
    }

    return found;
}

// A transaction that the frame opens before the first change of the window holds every change of the frame, also the ones that the hosts gather in transactions of their own, which nest in it.
void NativeViews::openTransaction() {
    if (transacting) {
        return;
    }

    [CATransaction begin];
    transacting = true;
}

void NativeViews::commitTransaction() {
    if (!transacting) {
        return;
    }

    [CATransaction commit];
    transacting = false;
}

NativeViews::HostView::HostView(NativeViews& owner, HaylenNativeViewHost* value) : views(owner), host(value) {}

NativeViews::HostView::~HostView() {
    [host close];
}

void NativeViews::HostView::update(const NativeViewClient::Frame& frame) {
    views.openTransaction();
    [host place:frame];
}

void NativeViews::HostView::setParams(std::string_view params) noexcept {
    id values = Bridge::fromJson(params);
    [host setParams:[values isKindOfClass:NSDictionary.class] ? values : @{}];
}

void NativeViews::HostView::pointer(const NativeViewClient::Pointer& pointer) {
    NSMutableDictionary<NSString*, id>* event = describe(pointer.modifiers);
    event[@"kind"] = Strings::toNSString(core::EnumNames<NativeViewClient::PointerKind>::name(pointer.kind));
    event[@"device"] = Strings::toNSString(core::EnumNames<NativeViewClient::PointerDevice>::name(pointer.device));
    event[@"id"] = @(pointer.id);
    event[@"x"] = @(pointer.position.x);
    event[@"y"] = @(pointer.position.y);
    event[@"button"] = Strings::toNSString(core::EnumNames<NativeViewClient::PointerButton>::name(pointer.button));
    event[@"scrollX"] = @(pointer.scroll.x);
    event[@"scrollY"] = @(pointer.scroll.y);
    event[@"precise"] = @(pointer.precise);
    [host pointer:event];
}

void NativeViews::HostView::key(const NativeViewClient::Key& key) {
    NSMutableDictionary<NSString*, id>* event = describe(key.modifiers);
    event[@"key"] = Strings::toNSString(key.key);
    event[@"down"] = @(key.down);
    event[@"repeat"] = @(key.repeat);
    [host key:event];
}

void NativeViews::HostView::text(std::string_view text) noexcept {
    [host text:Strings::toNSString(text)];
}

void NativeViews::HostView::focus(NativeViewClient::FocusEntry entry) noexcept {
    [host focus:entry];
}

void NativeViews::HostView::blur() noexcept {
    [host blur];
}

void NativeViews::HostView::release() noexcept {
    delete this;
}

NSMutableDictionary<NSString*, id>* NativeViews::HostView::describe(const NativeViewClient::Modifiers& held) {
    return [NSMutableDictionary dictionaryWithDictionary:@{@"shift" : @(held.shift), @"control" : @(held.control), @"alt" : @(held.alt), @"super" : @(held.super)}];
}

NativeViews::HostOverlay::HostOverlay(NativeViews& owner, HaylenNativeViewsLayer* holder, HaylenNativeOverlayView* value) : views(owner), layer(holder), view(value) {}

NativeViews::HostOverlay::~HostOverlay() {
    [layer removeChild:view];
}

// The overlay spans the whole pixels of its rectangle, and its drawable takes one pixel for each pixel of the window, so it lies in the layer right over the view of its layer.
void NativeViews::HostOverlay::update(const NativeOverlayClient::Frame& frame) {
    views.openTransaction();
    const CGFloat scale = [layer pixelsPerPoint];
    if (frame.visible) {
        width = std::max(1, static_cast<std::int32_t>(std::lround(frame.rect.width)));
        height = std::max(1, static_cast<std::int32_t>(std::lround(frame.rect.height)));
        view.frame = CGRectMake(frame.rect.x / scale, frame.rect.y / scale, frame.rect.width / scale, frame.rect.height / scale);
    }

    view.hidden = !frame.visible;
    [layer placeChild:view order:(static_cast<std::uint64_t>(frame.layer) * 2) + 1];
}

GpuSurface NativeViews::HostOverlay::getSurface() noexcept {
    const auto handle = static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>((__bridge void*)view.layer));
    return {.kind = gpu::SurfaceKind::MetalLayer, .layer = handle, .width = width, .height = height, .windowWidth = width, .windowHeight = height, .sampleCount = 1, .vsync = true, .transparent = true};
}

void NativeViews::HostOverlay::release() noexcept {
    delete this;
}

} // namespace haylen::platform::apple
