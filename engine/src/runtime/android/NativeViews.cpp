#include "runtime/android/NativeViews.hpp"

#include <android/keycodes.h>
#include <android/native_window_jni.h>

#include <exception>
#include <optional>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/gpu/Devices.hpp"
#include "runtime/NativeWindow.hpp"
#include "runtime/Process.hpp"
#include "runtime/android/InputEvents.hpp"

namespace haylen::platform::android {

NativeViews::NativeViews(std::shared_ptr<Jni> value, std::shared_ptr<Runtime> owner) : jni(std::move(value)), runtime(std::move(owner)) {
    const jclass views = jni->findClass("dev/haylen/HaylenNativeViews");
    createMethod = jni->findMethod(views, "create", "(J[B[B[BIIZI)V");
    updateMethod = jni->findMethod(views, "update", "(J[F[FZIZZ)V");
    paramsMethod = jni->findMethod(views, "setParams", "(J[B)V");
    pointerMethod = jni->findMethod(views, "pointer", "(J[B)V");
    keyMethod = jni->findMethod(views, "key", "(J[B)V");
    typedMethod = jni->findMethod(views, "typed", "(J[B)V");
    focusMethod = jni->findMethod(views, "focus", "(JZ)V");
    blurMethod = jni->findMethod(views, "blur", "(J)V");
    releaseMethod = jni->findMethod(views, "release", "(J)V");
    openOverlayMethod = jni->findMethod(views, "openOverlay", "(JI)V");
    updateOverlayMethod = jni->findMethod(views, "updateOverlay", "(JIIIIIZ)V");
    releaseOverlayMethod = jni->findMethod(views, "releaseOverlay", "(J)V");
    commitMethod = jni->findMethod(views, "commit", "(F)V");

    // Several key codes name one key, such as enter and the center of a directional pad, and the highest code is the key of a keyboard.
    for (std::int32_t code = 0; code <= AKEYCODE_PROFILE_SWITCH; ++code) {
        if (const auto index = core::EnumNames<input::Key>::indexOf(InputEvents::toKey(code))) {
            keyCodes[*index] = code;
        }
    }
}

// A device of Vulkan draws into any surface of the activity, so the content of the GUIs over a view goes into a `TextureView` over it, while the context of OpenGL ES draws its windows without alpha, which an overlay needs.
NativeViewsClient::Stacking NativeViews::getStacking() noexcept {
    return gpu::Devices::usesGlContext(runtime->getGraphics().getApi()) ? NativeViewsClient::Stacking::Above : NativeViewsClient::Stacking::Overlays;
}

NativeOverlayClient NativeViews::openOverlay(std::uint32_t output) {
    if (getStacking() != NativeViewsClient::Stacking::Overlays) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The context of OpenGL ES of Android draws without alpha, so the native views lie over the GUIs and no overlay opens over them.");
    }

    const std::uint64_t id = nextOverlay++;
    openedSurface = nullptr;
    jni->call(openOverlayMethod, {{.j = static_cast<jlong>(id)}, {.i = static_cast<jint>(output)}});
    ANativeWindow* surface = std::exchange(openedSurface, nullptr);
    if (surface == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "Android made no surface for an overlay over a native view, and logcat says why under the tag \"System.err\".");
    }

    auto* overlay = new HostOverlay(*this, id, surface);
    return overlay->getClient();
}

// Java asks the factory of the plugin once the frame ended, so a view without a factory reports its failure through its events.
NativeViewClient NativeViews::create(HaylenCallback events, const NativeViewsClient::Options& options) {
    if (!listening) {
        Process::getCurrent().getEmbedding().listen(core::ContractCallback::make<core::EmbeddingClient::Report>(&NativeViews::hearPlayer), {.owner = Process::getCurrent().getKernel().getOwner()});
        listening = true;
    }

    auto* view = new HostView(*this, options.id, events);
    hostViews.emplace(options.id, view);
    JNIEnv& env = jni->getEnv();
    const JavaLocalRef plugin = Jni::toBytes(env, options.plugin);
    const JavaLocalRef name = Jni::toBytes(env, options.view);
    const JavaLocalRef params = Jni::toBytes(env, options.params);
    jni->call(createMethod, {{.j = static_cast<jlong>(options.id)}, {.l = plugin.get()}, {.l = name.get()}, {.l = params.get()}, {.i = static_cast<jint>(options.mode)}, {.i = static_cast<jint>(options.interaction)}, {.z = Jni::toBoolean(options.focusable)}, {.i = static_cast<jint>(options.output)}});
    return view->getClient();
}

void NativeViews::receiveEvent(JNIEnv& env, std::uint64_t view, NativeViewsClient::EventKind kind, float width, float height, jbyteArray name, jbyteArray data, jbyteArray code, jbyteArray message) {
    Arrival arrival{.view = view, .kind = kind, .width = width, .height = height, .name = Jni::toString(env, name), .data = Jni::toString(env, data), .code = Jni::toString(env, code), .message = Jni::toString(env, message)};
    const std::scoped_lock lock(arrivalsLock);
    arrivals.push_back(std::move(arrival));
}

void NativeViews::receiveOverlaySurface(JNIEnv& env, jobject surface) {
    openedSurface = ANativeWindow_fromSurface(&env, surface);
}

void NativeViews::hearPlayer(const core::EmbeddingClient::Report& report) {
    if (report.kind == core::EmbeddingClient::ReportKind::FrameFinished) {
        Process::getCurrent().getCapabilities().get<NativeViews>().finishFrame();
    }
}

// The events go out of the lock before they reach their views, whose listeners may release views or make new ones.
void NativeViews::finishFrame() {
    {
        const std::scoped_lock lock(arrivalsLock);
        std::swap(arrivals, delivering);
    }

    for (const Arrival& arrival : delivering) {
        const auto found = hostViews.find(arrival.view);
        if (found == hostViews.end()) {
            continue;
        }

        found->second->report({.kind = arrival.kind, .size = {arrival.width, arrival.height}, .name = arrival.name, .data = arrival.data, .code = arrival.code, .message = arrival.message});
    }

    delivering.clear();
    jni->call(commitMethod, {{.f = NativeWindow::getScale()}});
}

std::string NativeViews::describe(const NativeViewClient::Pointer& pointer) const {
    core::Json event = describe(pointer.modifiers);
    event["kind"] = core::EnumNames<NativeViewClient::PointerKind>::name(pointer.kind);
    event["device"] = core::EnumNames<NativeViewClient::PointerDevice>::name(pointer.device);
    event["id"] = pointer.id;
    event["x"] = pointer.position.x;
    event["y"] = pointer.position.y;
    event["button"] = core::EnumNames<NativeViewClient::PointerButton>::name(pointer.button);
    event["scrollX"] = pointer.scroll.x;
    event["scrollY"] = pointer.scroll.y;
    event["precise"] = pointer.precise;
    return event.dump();
}

// A key also carries its key code and the meta state of Android, which the runtime dispatches to a view of the `texture` mode.
std::string NativeViews::describe(const NativeViewClient::Key& key) const {
    const std::optional<input::Key> known = core::EnumNames<input::Key>::fromName(key.key);
    const std::optional<std::size_t> index = known ? core::EnumNames<input::Key>::indexOf(*known) : std::nullopt;
    const std::int32_t code = index ? keyCodes[*index] : AKEYCODE_UNKNOWN;
    const std::int32_t meta = (key.modifiers.shift ? AMETA_SHIFT_ON : 0) | (key.modifiers.control ? AMETA_CTRL_ON : 0) | (key.modifiers.alt ? AMETA_ALT_ON : 0) | (key.modifiers.super ? AMETA_META_ON : 0);

    core::Json event = describe(key.modifiers);
    event["key"] = key.key;
    event["down"] = key.down;
    event["repeat"] = key.repeat;
    event["code"] = code;
    event["meta"] = meta;
    return event.dump();
}

core::Json NativeViews::describe(const NativeViewClient::Modifiers& held) {
    core::Json event = core::Json::object();
    event["shift"] = held.shift;
    event["control"] = held.control;
    event["alt"] = held.alt;
    event["super"] = held.super;
    return event;
}

NativeViews::HostView::HostView(NativeViews& owner, std::uint64_t value, HaylenCallback events) : views(owner), id(value), listener(events) {}

NativeViews::HostView::~HostView() {
    views.hostViews.erase(id);
    views.jni->call(views.releaseMethod, {{.j = static_cast<jlong>(id)}});
}

// A frame that places the view as the frame before it did reaches Java not at all, so a still screen crosses nothing.
void NativeViews::HostView::update(const NativeViewClient::Frame& frame) {
    const std::array<float, kFrameValues> next{frame.rect.x, frame.rect.y, frame.rect.width, frame.rect.height, frame.linear.x, frame.linear.y, frame.linear.z, frame.linear.w, frame.translation.x, frame.translation.y, frame.clip.x, frame.clip.y, frame.clip.width, frame.clip.height, frame.radii.x, frame.radii.y, frame.radii.z, frame.radii.w, frame.opacity};
    nextRegions.clear();
    for (const HaylenRect& region : frame.touchRegions) {
        nextRegions.insert(nextRegions.end(), {region.x, region.y, region.width, region.height});
    }

    const bool same = placed && next == values && nextRegions == regions && frame.visible == visible && frame.layer == layer && frame.dragsHorizontally == dragsHorizontally && frame.dragsVertically == dragsVertically;
    if (same) {
        return;
    }

    values = next;
    std::swap(regions, nextRegions);
    visible = frame.visible;
    layer = frame.layer;
    dragsHorizontally = frame.dragsHorizontally;
    dragsVertically = frame.dragsVertically;
    placed = true;

    JNIEnv& env = views.jni->getEnv();
    const JavaLocalRef placedValues = Jni::toFloatArray(env, values);
    const JavaLocalRef placedRegions = Jni::toFloatArray(env, regions);
    views.jni->call(views.updateMethod, {{.j = static_cast<jlong>(id)}, {.l = placedValues.get()}, {.l = placedRegions.get()}, {.z = Jni::toBoolean(visible)}, {.i = static_cast<jint>(layer)}, {.z = Jni::toBoolean(dragsHorizontally)}, {.z = Jni::toBoolean(dragsVertically)}});
}

void NativeViews::HostView::setParams(std::string_view params) noexcept {
    try {
        JNIEnv& env = views.jni->getEnv();
        const JavaLocalRef json = Jni::toBytes(env, params);
        views.jni->call(views.paramsMethod, {{.j = static_cast<jlong>(id)}, {.l = json.get()}});
    } catch (const std::exception& error) {
        core::Log::error("The parameters of a native view could not reach Android. {}", core::ExceptionText::describe(error));
    }
}

void NativeViews::HostView::pointer(const NativeViewClient::Pointer& pointer) {
    JNIEnv& env = views.jni->getEnv();
    const JavaLocalRef json = Jni::toBytes(env, views.describe(pointer));
    views.jni->call(views.pointerMethod, {{.j = static_cast<jlong>(id)}, {.l = json.get()}});
}

void NativeViews::HostView::key(const NativeViewClient::Key& key) {
    JNIEnv& env = views.jni->getEnv();
    const JavaLocalRef json = Jni::toBytes(env, views.describe(key));
    views.jni->call(views.keyMethod, {{.j = static_cast<jlong>(id)}, {.l = json.get()}});
}

void NativeViews::HostView::text(std::string_view text) noexcept {
    try {
        JNIEnv& env = views.jni->getEnv();
        const JavaLocalRef typed = Jni::toBytes(env, text);
        views.jni->call(views.typedMethod, {{.j = static_cast<jlong>(id)}, {.l = typed.get()}});
    } catch (const std::exception& error) {
        core::Log::error("The text that a native view takes could not reach Android. {}", core::ExceptionText::describe(error));
    }
}

void NativeViews::HostView::focus(NativeViewClient::FocusEntry entry) noexcept {
    views.jni->call(views.focusMethod, {{.j = static_cast<jlong>(id)}, {.z = Jni::toBoolean(entry == NativeViewClient::FocusEntry::Last)}});
}

void NativeViews::HostView::blur() noexcept {
    views.jni->call(views.blurMethod, {{.j = static_cast<jlong>(id)}});
}

void NativeViews::HostView::release() noexcept {
    delete this;
}

void NativeViews::HostView::report(const NativeViewsClient::Event& event) const {
    const HaylenPlatformNativeViewsEvent arguments = NativeViewsClient::Event::toC(event);
    listener.invoke(arguments.header);
}

NativeViews::HostOverlay::HostOverlay(NativeViews& owner, std::uint64_t value, ANativeWindow* surface) : views(owner), id(value), window(surface) {}

NativeViews::HostOverlay::~HostOverlay() {
    views.jni->call(views.releaseOverlayMethod, {{.j = static_cast<jlong>(id)}});
    ANativeWindow_release(window);
}

// The buffers of the surface take the size of the rectangle of the overlay before the device draws the frame into them, one pixel for one framebuffer pixel of the window.
void NativeViews::HostOverlay::update(const NativeOverlayClient::Frame& frame) {
    if (frame.visible) {
        const auto nextWidth = static_cast<std::int32_t>(frame.rect.width);
        const auto nextHeight = static_cast<std::int32_t>(frame.rect.height);
        if (nextWidth != width || nextHeight != height) {
            width = nextWidth;
            height = nextHeight;
            ANativeWindow_setBuffersGeometry(window, width, height, 0);
        }
    }

    views.jni->call(views.updateOverlayMethod, {{.j = static_cast<jlong>(id)}, {.i = static_cast<jint>(frame.rect.x)}, {.i = static_cast<jint>(frame.rect.y)}, {.i = static_cast<jint>(frame.rect.width)}, {.i = static_cast<jint>(frame.rect.height)}, {.i = static_cast<jint>(frame.layer)}, {.z = Jni::toBoolean(frame.visible)}});
}

GpuSurface NativeViews::HostOverlay::getSurface() noexcept {
    return {.kind = gpu::SurfaceKind::Android, .window = reinterpret_cast<std::uint64_t>(window), .width = width, .height = height, .windowWidth = width, .windowHeight = height, .sampleCount = 1, .vsync = true, .transparent = true};
}

void NativeViews::HostOverlay::release() noexcept {
    delete this;
}

} // namespace haylen::platform::android
