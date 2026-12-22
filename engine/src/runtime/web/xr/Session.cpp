#include "runtime/web/xr/Session.hpp"

#include <emscripten/em_macros.h>
#include <emscripten/emscripten.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "runtime/web/xr/Runtime.hpp"

// clang-format off
EM_JS_DEPS(haylen_web_xr_session, "$GL,$WebGPU");

// The views exist only inside the animation frame of the session that plays the frame of the engine, so the page answers -1 outside one.
EM_JS(int, haylen_js_xr_views, (double id, float* values, int capacity), {
    return Module.haylenRuntime.page.xr.views(id, HEAPF32.subarray(values >> 2, (values >> 2) + capacity * 14));
});

// The framebuffers and the textures of WebGL and the textures of WebGPU that the page hands out take a name of the module, which they keep while frames hand them out, so the engine meets the images of a swapchain again by their names. The engine holds a reference to every texture of WebGPU it draws into, so the name of a texture stays its own while the engine keeps it. A layer of 0 asks for the image of the view of the index, and any other layer for its face of the index.
EM_JS(int, haylen_js_xr_target, (double id, double layer, int index, double frame, double* values), {
    const xr = Module.haylenRuntime.page.xr;
    const target = layer === 0 ? xr.target(id, index) : xr.layerTarget(id, layer, index);
    if (target === null) {
        return 0;
    }

    const names = xr.names(id);
    const name = (object) => {
        if (object === null) {
            return 0;
        }

        if (!names.has(object)) {
            let named = 0;
            if (object instanceof WebGLFramebuffer) {
                named = GL.getNewId(GL.framebuffers);
                GL.framebuffers[named] = object;
            } else if (object instanceof WebGLTexture) {
                named = GL.getNewId(GL.textures);
                GL.textures[named] = object;
            } else {
                named = WebGPU.importJsTexture(object);
            }

            names.set(object, { named, frame });
        }

        const entry = names.get(object);
        entry.frame = frame;
        return entry.named;
    };

    HEAPF64.set([target.kind, name(target.color), name(target.depth), target.colorFormat, target.depthFormat, target.width, target.height, target.layer, target.layers, ...target.viewport], values >> 3);
    return 1;
});

// The page lets go of the names of the images that no frame handed out since the frame named, such as those of a session that the engine released, whose images the browser destroys.
EM_JS(void, haylen_js_xr_forget_names, (double id, double before), {
    const names = Module.haylenRuntime.page.xr.names(id);
    for (const [object, entry] of names) {
        if (entry.frame >= before) {
            continue;
        }

        if (object instanceof WebGLFramebuffer) {
            GL.framebuffers[entry.named] = null;
        } else if (object instanceof WebGLTexture) {
            GL.textures[entry.named] = null;
        } else {
            _wgpuTextureRelease(entry.named);
        }

        names.delete(object);
    }
});

EM_JS(double, haylen_js_xr_time, (double id), {
    return Module.haylenRuntime.page.xr.time(id);
});

// The page answers 1 for a tracked pose, 0 for a pose that the browser emulates or lacks, -1 outside a frame and -2 for a space that the session did not grant.
EM_JS(int, haylen_js_xr_locate, (double id, const char* target, const char* base, float* values), {
    return Module.haylenRuntime.page.xr.locate(id, UTF8ToString(target), UTF8ToString(base), HEAPF32.subarray(values >> 2, (values >> 2) + 7));
});

EM_JS(int, haylen_js_xr_bounds_count, (double id), {
    return Module.haylenRuntime.page.xr.boundsCount(id);
});

EM_JS(int, haylen_js_xr_bounds, (double id, float* values, int capacity), {
    return Module.haylenRuntime.page.xr.bounds(id, HEAPF32.subarray(values >> 2, (values >> 2) + capacity));
});

EM_JS(int, haylen_js_xr_frame_rates, (double id, float* values, int capacity), {
    return Module.haylenRuntime.page.xr.frameRates(id, HEAPF32.subarray(values >> 2, (values >> 2) + capacity));
});

EM_JS(double, haylen_js_xr_frame_rate, (double id), {
    return Module.haylenRuntime.page.xr.frameRate(id);
});

EM_JS(void, haylen_js_xr_request_frame_rate, (double id, double rate), {
    Module.haylenRuntime.page.xr.requestFrameRate(id, rate);
});

EM_JS(int, haylen_js_xr_request_view_scale, (double id, double scale), {
    return Module.haylenRuntime.page.xr.requestViewScale(id, scale);
});

EM_JS(double, haylen_js_xr_foveation, (double id), {
    return Module.haylenRuntime.page.xr.foveation(id);
});

EM_JS(int, haylen_js_xr_set_foveation, (double id, double level), {
    return Module.haylenRuntime.page.xr.setFoveation(id, level);
});

// The page answers the number of the layer, 0 where the browser composes no layers for the session, -1 for a space that the session did not grant and -2 for a layer that the browser refused, whose sentence `haylen_js_xr_layer_failure` then hands out.
EM_JS(double, haylen_js_xr_add_layer, (double id, const char* kind, const char* layout, const char* space, const float* values, int pixelWidth, int pixelHeight), {
    return Module.haylenRuntime.page.xr.addLayer(id, UTF8ToString(kind), UTF8ToString(layout), UTF8ToString(space), HEAPF32.slice(values >> 2, (values >> 2) + 15), pixelWidth, pixelHeight);
});

EM_JS(char*, haylen_js_xr_layer_failure, (), {
    return stringToNewUTF8(Module.haylenRuntime.page.xr.failure);
});

EM_JS(int, haylen_js_xr_update_layer, (double id, double layer, const float* values), {
    return Module.haylenRuntime.page.xr.updateLayer(id, layer, HEAPF32.slice(values >> 2, (values >> 2) + 15));
});

EM_JS(int, haylen_js_xr_remove_layer, (double id, double layer), {
    return Module.haylenRuntime.page.xr.removeLayer(id, layer);
});

// The sources of input exist only inside the animation frame of the session, so the page answers -1 outside one.
EM_JS(int, haylen_js_xr_inputs, (double id, double* values, int capacity), {
    return Module.haylenRuntime.page.xr.inputs(id, HEAPF64.subarray(values >> 3, (values >> 3) + capacity * 29));
});

EM_JS(char*, haylen_js_xr_input_profile, (double id, double input), {
    return stringToNewUTF8(Module.haylenRuntime.page.xr.inputProfile(id, input));
});

EM_JS(int, haylen_js_xr_pulse, (double id, double input, double strength, double milliseconds), {
    return Module.haylenRuntime.page.xr.pulse(id, input, strength, milliseconds);
});

EM_JS(void, haylen_js_xr_end, (double id), {
    Module.haylenRuntime.page.xr.end(id);
});

EM_JS(void, haylen_js_xr_release, (double id), {
    Module.haylenRuntime.page.xr.release(id);
});
// clang-format on

namespace haylen::platform::web::xr {

Session::Session(Runtime& owner, std::uint64_t value, core::ContractCallback callback) : runtime(owner), id(value), events(std::move(callback)) {}

// A session that shows nothing, hidden or before its first animation frame, plays the frame of the engine without views.
haylen::xr::SessionClient::Frame Session::beginFrame() {
    ++frames;
    const int count = haylen_js_xr_views(static_cast<double>(id), values.data(), static_cast<int>(kMaxViews));
    viewCount = count > 0 ? static_cast<std::uint32_t>(count) : 0;
    const double time = haylen_js_xr_time(static_cast<double>(id)) / 1000.0;
    const int inputs = haylen_js_xr_inputs(static_cast<double>(id), inputValues.data(), static_cast<int>(kMaxInputs));
    inputCount = inputs > 0 ? static_cast<std::uint32_t>(inputs) : 0;
    return {.displayTime = time, .shouldRender = viewCount > 0, .viewCount = viewCount};
}

haylen::xr::SessionClient::View Session::getView(std::uint32_t index) {
    if (index >= viewCount) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The frame of the session of WebXR has no view " + std::to_string(index) + ".");
    }

    const float* view = values.data() + static_cast<std::size_t>(index) * kViewFloats;
    const haylen::xr::SessionClient::Pose pose{.position = {view[0], view[1], view[2]}, .orientation = {view[3], view[4], view[5], view[6]}};
    const auto width = static_cast<std::uint32_t>(std::max(view[11], 0.0F));
    const auto height = static_cast<std::uint32_t>(std::max(view[12], 0.0F));
    return {.pose = pose, .fov = math::Vec4{view[7], view[8], view[9], view[10]}, .width = width, .height = height, .scale = view[13]};
}

haylen::xr::SessionClient::Target Session::getTarget(std::uint32_t index) {
    if (index >= viewCount) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The frame of the session of WebXR has no view " + std::to_string(index) + ".");
    }

    return readTarget(0, index, "The session of WebXR has images only inside its frames, while the person sees them.");
}

// The page answers only inside the animation frame of a session that the person sees, which is when the engine draws.
haylen::xr::SessionClient::Target Session::readTarget(std::uint64_t layer, std::uint32_t index, std::string_view absent) {
    std::array<double, kTargetNumbers> numbers{};
    if (haylen_js_xr_target(static_cast<double>(id), static_cast<double>(layer), static_cast<int>(index), static_cast<double>(frames), numbers.data()) == 0) {
        throw core::ContractError(HAYLEN_RESULT_FAILED, std::string(absent));
    }

    const math::Rect2D viewport{static_cast<float>(numbers[9]), static_cast<float>(numbers[10]), static_cast<float>(numbers[11]), static_cast<float>(numbers[12])};
    return {.kind = static_cast<haylen::xr::SessionClient::TargetKind>(numbers[0]), .api = Runtime::getApi(), .color = static_cast<std::uint64_t>(numbers[1]), .depth = static_cast<std::uint64_t>(numbers[2]), .colorFormat = static_cast<haylen::xr::SessionClient::ColorFormat>(numbers[3]), .depthFormat = static_cast<haylen::xr::SessionClient::DepthFormat>(numbers[4]), .width = static_cast<std::int32_t>(numbers[5]), .height = static_cast<std::int32_t>(numbers[6]), .layer = static_cast<std::uint32_t>(numbers[7]), .layers = static_cast<std::uint32_t>(numbers[8]), .viewport = viewport};
}

haylen::xr::SessionClient::Location Session::locate(haylen::xr::SessionClient::Space target, haylen::xr::SessionClient::Space base) {
    const std::string targetName(core::EnumNames<haylen::xr::SessionClient::Space>::name(target));
    const std::string baseName(core::EnumNames<haylen::xr::SessionClient::Space>::name(base));
    std::array<float, 7> pose{};
    const int found = haylen_js_xr_locate(static_cast<double>(id), targetName.c_str(), baseName.c_str(), pose.data());
    if (found == -2) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The browser did not grant the session the spaces \"" + targetName + "\" and \"" + baseName + "\". Ask for the space when the session opens, or name it among the optional features.");
    }

    if (found == -1) {
        throw core::ContractError(HAYLEN_RESULT_FAILED, "The session of WebXR locates spaces only inside its frames, while the app updates.");
    }

    const haylen::xr::SessionClient::Pose located{.position = {pose[0], pose[1], pose[2]}, .orientation = {pose[3], pose[4], pose[5], pose[6]}};
    return {.tracked = found == 1, .pose = located};
}

// The bounds take the storage of the bounds before them, so reading them again allocates only when they grew.
std::uint32_t Session::getBoundsCount() noexcept {
    const int count = haylen_js_xr_bounds_count(static_cast<double>(id));
    bounds.resize(static_cast<std::size_t>(count) * 2);
    const int written = haylen_js_xr_bounds(static_cast<double>(id), bounds.data(), static_cast<int>(bounds.size()));
    return static_cast<std::uint32_t>(written / 2);
}

haylen::math::Vec2 Session::getBoundsPoint(std::uint32_t index) {
    const std::size_t first = static_cast<std::size_t>(index) * 2;
    if (first + 1 >= bounds.size()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The bounds of the session of WebXR have " + std::to_string(bounds.size() / 2) + " points, so they have no point " + std::to_string(index) + ".");
    }

    return {bounds[first], bounds[first + 1]};
}

std::uint32_t Session::getFrameRateCount() noexcept {
    std::array<float, kMaxFrameRates> rates{};
    return static_cast<std::uint32_t>(haylen_js_xr_frame_rates(static_cast<double>(id), rates.data(), static_cast<int>(kMaxFrameRates)));
}

float Session::getOfferedFrameRate(std::uint32_t index) {
    std::array<float, kMaxFrameRates> rates{};
    const int count = haylen_js_xr_frame_rates(static_cast<double>(id), rates.data(), static_cast<int>(kMaxFrameRates));
    if (index >= static_cast<std::uint32_t>(count)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The session of WebXR offers " + std::to_string(count) + " frame rates, so it has no frame rate " + std::to_string(index) + ".");
    }

    return rates[index];
}

float Session::getFrameRate() noexcept {
    return static_cast<float>(haylen_js_xr_frame_rate(static_cast<double>(id)));
}

// The browser takes only a rate that it offers, and the page reports a rate that the device refuses later as an error of the app.
void Session::requestFrameRate(float rate) {
    std::array<float, kMaxFrameRates> rates{};
    const int count = haylen_js_xr_frame_rates(static_cast<double>(id), rates.data(), static_cast<int>(kMaxFrameRates));
    if (count == 0) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The browser offers no frame rates for the session, so the device keeps its own.");
    }

    const auto offered = rates.begin() + count;
    if (std::find(rates.begin(), offered, rate) == offered) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The session of WebXR does not offer the frame rate " + std::to_string(rate) + ". Pick one of the frame rates that the session offers.");
    }

    haylen_js_xr_request_frame_rate(static_cast<double>(id), rate);
}

void Session::requestViewScale(float scale) {
    if (!(scale > 0.0F && scale <= 1.0F)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The scale of the views of a session is above 0 and at most 1.");
    }

    if (haylen_js_xr_request_view_scale(static_cast<double>(id), scale) == 0) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The views of WebXR in this browser take no scale, so they keep the size that the browser recommends.");
    }
}

float Session::getFoveation() noexcept {
    return static_cast<float>(haylen_js_xr_foveation(static_cast<double>(id)));
}

void Session::setFoveation(float level) {
    if (!(level >= 0.0F && level <= 1.0F)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The foveation of a session is from 0 to 1.");
    }

    if (haylen_js_xr_set_foveation(static_cast<double>(id), level) == 0) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The layer of this session of WebXR has no fixed foveation on this device.");
    }
}

// The page writes each source as its number, its hand, its ray, its aim and its grip as a tracked flag and a pose of seven numbers each, the flag of the grip between them, the trigger, the squeeze, the thumbstick, the touchpad and the bits of the buttons and the touches, and whether the source is a hand.
haylen::xr::SessionClient::InputSource Session::getInputSource(std::uint32_t index) {
    const double* input = findInput(index);
    haylen::xr::SessionClient::InputSource source;
    source.id = static_cast<std::uint64_t>(input[0]);
    source.handedness = static_cast<haylen::xr::SessionClient::Handedness>(input[1]);
    source.targetRayMode = static_cast<haylen::xr::SessionClient::TargetRayMode>(input[2]);
    source.aim = readLocation(input + 3);
    source.hasGrip = input[11] != 0.0;
    source.grip = readLocation(input + 12);
    source.trigger = static_cast<float>(input[20]);
    source.squeeze = static_cast<float>(input[21]);
    source.thumbstick = {static_cast<float>(input[22]), static_cast<float>(input[23])};
    source.touchpad = {static_cast<float>(input[24]), static_cast<float>(input[25])};
    source.buttons = static_cast<std::uint32_t>(input[26]);
    source.touches = static_cast<std::uint32_t>(input[27]);
    source.hand = input[28] != 0.0;
    return source;
}

std::string_view Session::getInputProfile(std::uint32_t index) {
    const double* input = findInput(index);
    const std::unique_ptr<char, decltype(&std::free)> text(haylen_js_xr_input_profile(static_cast<double>(id), input[0]), &std::free);
    profile.assign(text.get());
    return profile;
}

void Session::pulse(std::uint64_t input, float strength, float seconds) {
    if (!(strength >= 0.0F && strength <= 1.0F) || !(seconds >= 0.0F)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A pulse of a source of input of WebXR needs a strength from 0 to 1 and seconds of 0 or more.");
    }

    const int answer = haylen_js_xr_pulse(static_cast<double>(id), static_cast<double>(input), strength, static_cast<double>(seconds) * 1000.0);
    if (answer == -1) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The session of WebXR has no source of input " + std::to_string(input) + ".");
    }

    if (answer == 0) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The source of input " + std::to_string(input) + " of the session of WebXR has no motor that the browser runs.");
    }
}

haylen::xr::SessionClient::Location Session::readLocation(const double* numbers) noexcept {
    const math::Vec3 position{static_cast<float>(numbers[1]), static_cast<float>(numbers[2]), static_cast<float>(numbers[3])};
    const math::Quat orientation{static_cast<float>(numbers[4]), static_cast<float>(numbers[5]), static_cast<float>(numbers[6]), static_cast<float>(numbers[7])};
    return {.tracked = numbers[0] != 0.0, .pose = {.position = position, .orientation = orientation}};
}

const double* Session::findInput(std::uint32_t index) const {
    if (index >= inputCount) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The frame of the session of WebXR has no source of input " + std::to_string(index) + ".");
    }

    return inputValues.data() + static_cast<std::size_t>(index) * kInputNumbers;
}

// A browser without the feature `layers` answers 0, so the engine draws the layer into the views itself.
std::uint64_t Session::addLayer(const haylen::xr::SessionClient::LayerShape& shape) {
    const std::array<float, kLayerFloats> floats = toFloats(shape);
    const std::string kind(core::EnumNames<haylen::xr::SessionClient::LayerKind>::name(shape.kind));
    const std::string layout(core::EnumNames<haylen::xr::SessionClient::LayerLayout>::name(shape.layout));
    const std::string space(core::EnumNames<haylen::xr::SessionClient::Space>::name(shape.space));
    const double layer = haylen_js_xr_add_layer(static_cast<double>(id), kind.c_str(), layout.c_str(), space.c_str(), floats.data(), static_cast<int>(shape.pixelWidth), static_cast<int>(shape.pixelHeight));
    if (layer == 0.0) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The browser composes no layers for the session of WebXR, so the 3D renderer draws them into its views.");
    }

    if (layer == -1.0) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The browser did not grant the session the space \"" + space + "\" of the layer. Ask for the space when the session opens, or name it among the optional features.");
    }

    if (layer == -2.0) {
        const std::unique_ptr<char, decltype(&std::free)> failure(haylen_js_xr_layer_failure(), &std::free);
        throw core::ContractError(HAYLEN_RESULT_FAILED, "The browser did not make the " + kind + " layer of WebXR: " + failure.get());
    }

    return static_cast<std::uint64_t>(layer);
}

void Session::updateLayer(std::uint64_t layer, const haylen::xr::SessionClient::LayerShape& shape) {
    const std::array<float, kLayerFloats> floats = toFloats(shape);
    if (haylen_js_xr_update_layer(static_cast<double>(id), static_cast<double>(layer), floats.data()) == 0) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The session of WebXR has no layer " + std::to_string(layer) + ".");
    }
}

haylen::xr::SessionClient::Target Session::getLayerTarget(std::uint64_t layer, std::uint32_t face) {
    return readTarget(layer, face, "The session of WebXR has the images of its layers only inside its frames, while the person sees them.");
}

void Session::removeLayer(std::uint64_t layer) {
    if (haylen_js_xr_remove_layer(static_cast<double>(id), static_cast<double>(layer)) == 0) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The session of WebXR has no layer " + std::to_string(layer) + ".");
    }
}

std::array<float, Session::kLayerFloats> Session::toFloats(const haylen::xr::SessionClient::LayerShape& shape) noexcept {
    const haylen::xr::SessionClient::Pose& pose = shape.pose;
    return {pose.position.x, pose.position.y, pose.position.z, pose.orientation.x, pose.orientation.y, pose.orientation.z, pose.orientation.w, shape.width, shape.height, shape.radius, shape.centralAngle, shape.aspectRatio, shape.centralHorizontalAngle, shape.upperVerticalAngle, shape.lowerVerticalAngle};
}

// The page reports the states of the end after the call, as the browser ends the session.
void Session::close() noexcept {
    haylen_js_xr_end(static_cast<double>(id));
}

void Session::endFrame() {
    if (frames > kNamedFrames) {
        haylen_js_xr_forget_names(static_cast<double>(id), static_cast<double>(frames - kNamedFrames));
    }
}

void Session::release() noexcept {
    haylen_js_xr_forget_names(static_cast<double>(id), std::numeric_limits<double>::infinity());
    haylen_js_xr_release(static_cast<double>(id));
    runtime.forget(id);
}

void Session::report(const haylen::xr::SessionClient::Event& event) {
    if (state == haylen::xr::SessionClient::State::Ended) {
        return;
    }

    if (event.kind == haylen::xr::SessionClient::EventKind::StateChanged) {
        state = event.state;
    } else if (event.kind != haylen::xr::SessionClient::EventKind::BoundsChanged) {
        state = haylen::xr::SessionClient::State::Ended;
    }

    events.invoke(haylen::xr::SessionClient::Event::toC(event).header);
}

} // namespace haylen::platform::web::xr
