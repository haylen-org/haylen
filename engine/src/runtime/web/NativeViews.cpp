#include "runtime/web/NativeViews.hpp"

#include <emscripten/emscripten.h>

#include <string>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "runtime/Process.hpp"
#include "runtime/web/Services.hpp"

// clang-format off
EM_JS_DEPS(haylen_web_native_views, "$specialHTMLTargets");

EM_JS(void, haylen_js_native_view_create, (double id, const char* plugin, const char* view, const char* params, int mode, int interaction, int focusable, int cutouts, int output), {
    Module.haylenRuntime.page.nativeViews.create(id, UTF8ToString(plugin), UTF8ToString(view), UTF8ToString(params), mode, interaction, focusable !== 0, cutouts !== 0, output);
});

EM_JS(void, haylen_js_native_view_update, (double id, const float* values, const float* regions, int regionCount), {
    Module.haylenRuntime.page.nativeViews.update(id, HEAPF32.slice(values >> 2, (values >> 2) + 23), HEAPF32.slice(regions >> 2, (regions >> 2) + regionCount * 4));
});

EM_JS(void, haylen_js_native_view_params, (double id, const char* params), {
    Module.haylenRuntime.page.nativeViews.setParams(id, UTF8ToString(params));
});

EM_JS(void, haylen_js_native_view_pointer, (double id, int kind, int device, double pointer, float x, float y, int button, float scrollX, float scrollY, int precise, int modifiers), {
    Module.haylenRuntime.page.nativeViews.pointer(id, kind, device, pointer, x, y, button, scrollX, scrollY, precise !== 0, modifiers);
});

EM_JS(void, haylen_js_native_view_key, (double id, const char* key, int down, int repeat, int modifiers), {
    Module.haylenRuntime.page.nativeViews.key(id, UTF8ToString(key), down !== 0, repeat !== 0, modifiers);
});

EM_JS(void, haylen_js_native_view_text, (double id, const char* text), {
    Module.haylenRuntime.page.nativeViews.text(id, UTF8ToString(text));
});

EM_JS(void, haylen_js_native_view_focus, (double id, int last), {
    Module.haylenRuntime.page.nativeViews.focus(id, last !== 0);
});

EM_JS(void, haylen_js_native_view_blur, (double id), {
    Module.haylenRuntime.page.nativeViews.blur(id);
});

EM_JS(void, haylen_js_native_view_release, (double id), {
    Module.haylenRuntime.page.nativeViews.release(id);
});

EM_JS(void, haylen_js_native_overlay_open, (int id, int output), {
    specialHTMLTargets["!haylen-native-overlay-" + id] = Module.haylenRuntime.page.nativeViews.openOverlay(id, output);
});

EM_JS(void, haylen_js_native_overlay_update, (int id, float x, float y, float width, float height, int layer, int visible), {
    Module.haylenRuntime.page.nativeViews.updateOverlay(id, x, y, width, height, layer, visible !== 0);
});

EM_JS(void, haylen_js_native_overlay_release, (int id), {
    delete specialHTMLTargets["!haylen-native-overlay-" + id];
    Module.haylenRuntime.page.nativeViews.releaseOverlay(id);
});

EM_JS(void, haylen_js_native_views_flush, (), {
    Module.haylenRuntime.page.nativeViews.flush();
});
// clang-format on

namespace haylen::platform::web {

// A WebGPU device draws into any canvas of the page, so the content of the GUIs over a view goes into a canvas over it, while a WebGL2 context draws only into the canvas of the window.
NativeViewsClient::Stacking NativeViews::getStacking() noexcept {
    return Services::getGraphicsApi() == gpu::Api::WebGpu ? NativeViewsClient::Stacking::Overlays : NativeViewsClient::Stacking::Cutouts;
}

NativeOverlayClient NativeViews::openOverlay(std::uint32_t output) {
    if (getStacking() != NativeViewsClient::Stacking::Overlays) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "A WebGL2 context draws only into the canvas of the window, so the page stacks its native views under that canvas and opens no overlay.");
    }

    auto* overlay = new PageOverlay(nextOverlay++, output);
    return overlay->getClient();
}

// The page asks the factory that the web module of the plugin added for the view after the call returns, so a view without a factory reports its failure through its events. The page shows a view as a picture only through the frames of a video stream that its plugin draws, since it cannot read the pixels of its elements.
NativeViewClient NativeViews::create(HaylenCallback events, const NativeViewsClient::Options& options) {
    if (options.mode == NativeViewsClient::Mode::Texture) {
        const core::ContractCallback held(events);
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "A web page cannot read the pixels of its elements, so it shows a view as a picture only in the \"stream\" mode, whose frames the plugin draws.");
    }

    if (!listening) {
        Process::getCurrent().getEmbedding().listen(core::ContractCallback::make<core::EmbeddingClient::Report>(&NativeViews::hearPlayer), {.owner = Process::getCurrent().getKernel().getOwner()});
        listening = true;
    }

    auto* view = new PageView(*this, options.id, events);
    pageViews.emplace(options.id, view);
    haylen_js_native_view_create(static_cast<double>(options.id), std::string(options.plugin).c_str(), std::string(options.view).c_str(), std::string(options.params).c_str(), static_cast<int>(options.mode), static_cast<int>(options.interaction), options.focusable ? 1 : 0, getStacking() == NativeViewsClient::Stacking::Cutouts ? 1 : 0, static_cast<int>(options.output));
    return view->getClient();
}

void NativeViews::report(std::uint64_t view, const NativeViewsClient::Event& event) const {
    if (const auto found = pageViews.find(view); found != pageViews.end()) {
        found->second->report(event);
    }
}

void NativeViews::hearPlayer(const core::EmbeddingClient::Report& report) {
    if (report.kind == core::EmbeddingClient::ReportKind::FrameFinished) {
        haylen_js_native_views_flush();
    }
}

NativeViews::PageView::PageView(NativeViews& owner, std::uint64_t value, HaylenCallback events) : views(owner), id(value), listener(events) {}

NativeViews::PageView::~PageView() {
    views.pageViews.erase(id);
    haylen_js_native_view_release(static_cast<double>(id));
}

void NativeViews::PageView::update(const NativeViewClient::Frame& frame) {
    values = {frame.rect.x, frame.rect.y, frame.rect.width, frame.rect.height, frame.linear.x, frame.linear.y, frame.linear.z, frame.linear.w, frame.translation.x, frame.translation.y, frame.clip.x, frame.clip.y, frame.clip.width, frame.clip.height, frame.radii.x, frame.radii.y, frame.radii.z, frame.radii.w, frame.opacity, frame.visible ? 1.0F : 0.0F, static_cast<float>(frame.layer), frame.dragsHorizontally ? 1.0F : 0.0F, frame.dragsVertically ? 1.0F : 0.0F};
    regions.clear();
    for (const HaylenRect& region : frame.touchRegions) {
        regions.insert(regions.end(), {region.x, region.y, region.width, region.height});
    }

    haylen_js_native_view_update(static_cast<double>(id), values.data(), regions.data(), static_cast<int>(frame.touchRegions.size()));
}

void NativeViews::PageView::setParams(std::string_view params) noexcept {
    haylen_js_native_view_params(static_cast<double>(id), std::string(params).c_str());
}

void NativeViews::PageView::pointer(const NativeViewClient::Pointer& pointer) {
    const int modifiers = toBits(pointer.modifiers);
    haylen_js_native_view_pointer(static_cast<double>(id), static_cast<int>(pointer.phase), static_cast<int>(pointer.device), static_cast<double>(pointer.id), pointer.position.x, pointer.position.y, static_cast<int>(pointer.button), pointer.scroll.x, pointer.scroll.y, pointer.precise ? 1 : 0, modifiers);
}

void NativeViews::PageView::key(const NativeViewClient::Key& key) {
    const int modifiers = toBits(key.modifiers);
    haylen_js_native_view_key(static_cast<double>(id), std::string(key.key).c_str(), key.down ? 1 : 0, key.repeat ? 1 : 0, modifiers);
}

void NativeViews::PageView::text(std::string_view text) noexcept {
    haylen_js_native_view_text(static_cast<double>(id), std::string(text).c_str());
}

void NativeViews::PageView::focus(NativeViewClient::FocusEntry entry) noexcept {
    haylen_js_native_view_focus(static_cast<double>(id), entry == NativeViewClient::FocusEntry::Last ? 1 : 0);
}

void NativeViews::PageView::blur() noexcept {
    haylen_js_native_view_blur(static_cast<double>(id));
}

void NativeViews::PageView::release() noexcept {
    delete this;
}

void NativeViews::PageView::report(const NativeViewsClient::Event& event) const {
    const HaylenPlatformNativeViewsEvent arguments = NativeViewsClient::Event::toC(event);
    listener.invoke(arguments.header);
}

// The page reads the modifiers as the bits of shift, control, alt and the super key, from the lowest.
int NativeViews::PageView::toBits(const NativeViewClient::Modifiers& held) noexcept {
    return (held.shift ? 1 : 0) | (held.control ? 2 : 0) | (held.alt ? 4 : 0) | (held.super ? 8 : 0);
}

NativeViews::PageOverlay::PageOverlay(int value, std::uint32_t output) : id(value), canvas("!haylen-native-overlay-" + std::to_string(value)) {
    haylen_js_native_overlay_open(id, static_cast<int>(output));
}

NativeViews::PageOverlay::~PageOverlay() {
    haylen_js_native_overlay_release(id);
}

// The canvas of the overlay takes the size of its rectangle, which its drawable spans one pixel for one pixel of the window.
void NativeViews::PageOverlay::update(const NativeOverlayClient::Frame& frame) {
    if (frame.visible) {
        width = static_cast<std::int32_t>(frame.rect.width);
        height = static_cast<std::int32_t>(frame.rect.height);
    }

    haylen_js_native_overlay_update(id, frame.rect.x, frame.rect.y, frame.rect.width, frame.rect.height, static_cast<int>(frame.layer), frame.visible ? 1 : 0);
}

GpuSurface NativeViews::PageOverlay::getSurface() noexcept {
    return {.kind = gpu::SurfaceKind::WebCanvas, .canvas = canvas, .width = width, .height = height, .windowWidth = width, .windowHeight = height, .sampleCount = 1, .vsync = true, .transparent = true};
}

void NativeViews::PageOverlay::release() noexcept {
    delete this;
}

} // namespace haylen::platform::web
