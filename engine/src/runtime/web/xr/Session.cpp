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
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/xr/Hand.hpp"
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

EM_JS(void, haylen_js_xr_set_depth_range, (double id, double nearPlane, double farPlane), {
    Module.haylenRuntime.page.xr.setDepthRange(id, nearPlane, farPlane);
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

// What the session tracks takes two calls, one that gathers the records and tells their size and one that copies them into the memory of the engine.
EM_JS(int, haylen_js_xr_tracking_size, (double id), {
    return Module.haylenRuntime.page.xr.trackingSize(id);
});

EM_JS(void, haylen_js_xr_tracking_read, (double id, double* values, int count), {
    Module.haylenRuntime.page.xr.readTracking(id, HEAPF64.subarray(values >> 3, (values >> 3) + count));
});

EM_JS(char*, haylen_js_xr_tracking_label, (double id, int index), {
    return stringToNewUTF8(Module.haylenRuntime.page.xr.label(id, index));
});

EM_JS(double, haylen_js_xr_add_anchor, (double id, const float* values), {
    return Module.haylenRuntime.page.xr.addAnchor(id, HEAPF32.subarray(values >> 2, (values >> 2) + 7));
});

EM_JS(int, haylen_js_xr_remove_anchor, (double id, double anchor), {
    return Module.haylenRuntime.page.xr.removeAnchor(id, anchor);
});

EM_JS(double, haylen_js_xr_add_hit_test, (double id, const char* space, const float* values, int kinds), {
    return Module.haylenRuntime.page.xr.addHitTest(id, UTF8ToString(space), HEAPF32.subarray(values >> 2, (values >> 2) + 6), kinds);
});

EM_JS(int, haylen_js_xr_remove_hit_test, (double id, double test), {
    return Module.haylenRuntime.page.xr.removeHitTest(id, test);
});

EM_JS(char*, haylen_js_xr_features, (double id), {
    return stringToNewUTF8(Module.haylenRuntime.page.xr.enabledFeatures(id));
});

EM_JS(char*, haylen_js_xr_blend_mode, (double id), {
    return stringToNewUTF8(Module.haylenRuntime.page.xr.blendMode(id));
});

EM_JS(void, haylen_js_xr_end, (double id), {
    Module.haylenRuntime.page.xr.end(id);
});

EM_JS(void, haylen_js_xr_release, (double id), {
    Module.haylenRuntime.page.xr.release(id);
});
// clang-format on

namespace haylen::platform::web::xr {

Session::Session(Runtime& owner, std::uint64_t value, core::ContractCallback callback, haylen::xr::TrackingClient published) : runtime(owner), id(value), events(std::move(callback)), tracking(published) {}

// A session that shows nothing, hidden or before its first animation frame, plays the frame of the engine without views.
haylen::xr::SessionClient::Frame Session::beginFrame() {
    ++frames;
    const int count = haylen_js_xr_views(static_cast<double>(id), values.data(), static_cast<int>(kMaxViews));
    viewCount = count > 0 ? static_cast<std::uint32_t>(count) : 0;
    const double time = haylen_js_xr_time(static_cast<double>(id)) / 1000.0;
    const int inputs = haylen_js_xr_inputs(static_cast<double>(id), inputValues.data(), static_cast<int>(kMaxInputs));
    inputCount = inputs > 0 ? static_cast<std::uint32_t>(inputs) : 0;
    publishTracking();
    return {.displayTime = time, .shouldRender = viewCount > 0, .viewCount = viewCount};
}

// The records hold only what the browser tracks in this frame, so a frame outside an animation frame of the session publishes nothing and keeps what came before.
void Session::publishTracking() {
    const int size = haylen_js_xr_tracking_size(static_cast<double>(id));
    if (size <= 0) {
        return;
    }

    trackingValues.resize(static_cast<std::size_t>(size));
    haylen_js_xr_tracking_read(static_cast<double>(id), trackingValues.data(), size);
    std::size_t at = 0;
    while (at < trackingValues.size()) {
        const double kind = trackingValues[at];
        const double number = *readNumbers(at + 1, 1);
        if (kind == kHandRecord) {
            at = publishHand(at + 1);
        } else if (kind == kPlaneRecord) {
            at = publishPlane(at + 1);
        } else if (kind == kMeshRecord) {
            at = publishMesh(at + 1);
        } else if (kind == kAnchorRecord) {
            const haylen::xr::SessionClient::Location location = readLocation(readNumbers(at + 2, kLocationNumbers));
            tracking.setAnchor({.id = static_cast<std::uint64_t>(number), .location = location});
            at += 2 + kLocationNumbers;
        } else if (kind == kHandLostRecord) {
            tracking.removeHand(number == 1.0 ? haylen::xr::SessionClient::Handedness::Left : haylen::xr::SessionClient::Handedness::Right);
            at += 2;
        } else if (kind == kPlaneLostRecord) {
            tracking.removePlane(static_cast<std::uint64_t>(number));
            at += 2;
        } else if (kind == kMeshLostRecord) {
            tracking.removeMesh(static_cast<std::uint64_t>(number));
            at += 2;
        } else if (kind == kAnchorLostRecord) {
            tracking.removeAnchor(static_cast<std::uint64_t>(number));
            at += 2;
        } else if (kind == kHitsRecord) {
            at = publishHits(at + 1);
        } else {
            throw core::ContractError(HAYLEN_RESULT_FAILED, "The page wrote a record of what WebXR tracks that this version of Haylen does not know.");
        }
    }
}

// A hand holds its side, its pinch, the location of its aim and the location and radius of each of its joints, the palm first.
std::size_t Session::publishHand(std::size_t at) {
    constexpr std::size_t kJointNumbers = kLocationNumbers + 1;
    const double* hand = readNumbers(at, 2 + kLocationNumbers + haylen::xr::Hand::kJoints * kJointNumbers);
    const auto handedness = hand[0] == 1.0 ? haylen::xr::SessionClient::Handedness::Left : haylen::xr::SessionClient::Handedness::Right;
    joints.resize(haylen::xr::Hand::kJoints);
    for (std::size_t index = 0; index < joints.size(); ++index) {
        const double* joint = hand + 2 + kLocationNumbers + index * kJointNumbers;
        joints[index] = haylen::xr::TrackingClient::Joint::toC({.location = readLocation(joint), .radius = static_cast<float>(joint[kLocationNumbers])});
    }

    tracking.setHand({.handedness = handedness, .pinch = static_cast<float>(hand[1]), .aim = readLocation(hand + 2)}, joints);
    return at + 2 + kLocationNumbers + haylen::xr::Hand::kJoints * kJointNumbers;
}

// A plane holds its number, its location, its alignment, its label and its outline in the x and z of its pose.
std::size_t Session::publishPlane(std::size_t at) {
    const double* plane = readNumbers(at, 4 + kLocationNumbers);
    const auto count = static_cast<std::size_t>(plane[3 + kLocationNumbers]);
    const double* points = readNumbers(at + 4 + kLocationNumbers, count * 2);
    polygon.resize(count);
    for (std::size_t index = 0; index < count; ++index) {
        polygon[index] = core::ContractValues::toC(math::Vec2{static_cast<float>(points[index * 2]), static_cast<float>(points[(index * 2) + 1])});
    }

    const std::array alignments{haylen::xr::TrackingClient::PlaneAlignment::Horizontal, haylen::xr::TrackingClient::PlaneAlignment::Vertical, haylen::xr::TrackingClient::PlaneAlignment::Arbitrary};
    const auto alignment = alignments[std::min(static_cast<std::size_t>(plane[1 + kLocationNumbers]), alignments.size() - 1)];
    const std::string label = readLabel(plane[2 + kLocationNumbers]);
    tracking.setPlane({.id = static_cast<std::uint64_t>(plane[0]), .pose = readLocation(plane + 1).pose, .alignment = alignment, .label = label}, polygon);
    return at + 4 + kLocationNumbers + count * 2;
}

// A mesh holds its number, its location, its label, the counts of its vertices and indices, and then them.
std::size_t Session::publishMesh(std::size_t at) {
    const double* mesh = readNumbers(at, 4 + kLocationNumbers);
    const auto vertexCount = static_cast<std::size_t>(mesh[2 + kLocationNumbers]);
    const auto indexCount = static_cast<std::size_t>(mesh[3 + kLocationNumbers]);
    const double* data = readNumbers(at + 4 + kLocationNumbers, (vertexCount * 3) + indexCount);
    vertices.resize(vertexCount);
    for (std::size_t index = 0; index < vertexCount; ++index) {
        vertices[index] = core::ContractValues::toC(math::Vec3{static_cast<float>(data[index * 3]), static_cast<float>(data[(index * 3) + 1]), static_cast<float>(data[(index * 3) + 2])});
    }

    indices.resize(indexCount);
    for (std::size_t index = 0; index < indexCount; ++index) {
        indices[index] = static_cast<std::uint32_t>(data[(vertexCount * 3) + index]);
    }

    const std::string label = readLabel(mesh[1 + kLocationNumbers]);
    tracking.setMesh({.id = static_cast<std::uint64_t>(mesh[0]), .pose = readLocation(mesh + 1).pose, .label = label}, vertices, indices);
    return at + 4 + kLocationNumbers + (vertexCount * 3) + indexCount;
}

// The browser tells no kind of the surface that a ray meets, so every hit of WebXR is a surface.
std::size_t Session::publishHits(std::size_t at) {
    const double* header = readNumbers(at, 2);
    const auto count = static_cast<std::size_t>(header[1]);
    const double* data = readNumbers(at + 2, count * (kLocationNumbers + 1));
    hits.resize(count);
    for (std::size_t index = 0; index < count; ++index) {
        const double* hit = data + (index * (kLocationNumbers + 1));
        const haylen::xr::TrackingClient::Hit published{.pose = readLocation(hit).pose, .distance = static_cast<float>(hit[kLocationNumbers]), .kind = haylen::xr::SessionClient::HitKind::Surface};
        hits[index] = haylen::xr::TrackingClient::Hit::toC(published);
    }

    tracking.setHits(static_cast<std::uint64_t>(header[0]), hits);
    return at + 2 + (count * (kLocationNumbers + 1));
}

std::string Session::readLabel(double index) const {
    if (index < 0.0) {
        return {};
    }

    const std::unique_ptr<char, decltype(&std::free)> text(haylen_js_xr_tracking_label(static_cast<double>(id), static_cast<int>(index)), &std::free);
    return text.get();
}

// A record that runs past the numbers that the page wrote is damaged, which this version of Haylen did not write.
const double* Session::readNumbers(std::size_t at, std::size_t count) const {
    if (at + count > trackingValues.size()) {
        throw core::ContractError(HAYLEN_RESULT_FAILED, "The page wrote a damaged record of what WebXR tracks.");
    }

    return trackingValues.data() + at;
}

// The browser tells the features of a session once it started, which no longer change.
std::uint32_t Session::getFeatureCount() noexcept {
    if (!featuresRead && state != haylen::xr::SessionClient::State::Idle) {
        const std::unique_ptr<char, decltype(&std::free)> text(haylen_js_xr_features(static_cast<double>(id)), &std::free);
        const std::string_view line(text.get());
        for (std::size_t start = 0; start < line.size();) {
            const std::size_t comma = std::min(line.find(',', start), line.size());
            features.emplace_back(line.substr(start, comma - start));
            start = comma + 1;
        }

        featuresRead = true;
    }

    return static_cast<std::uint32_t>(features.size());
}

std::string_view Session::getFeature(std::uint32_t index) {
    if (index >= getFeatureCount()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The session of WebXR has no feature " + std::to_string(index) + ".");
    }

    return features[index];
}

haylen::xr::SessionClient::BlendMode Session::getOfferedBlendMode(std::uint32_t index) {
    if (index > 0) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The device of a session of WebXR offers one blend mode, the one that the browser picks.");
    }

    return getBlendMode();
}

haylen::xr::SessionClient::BlendMode Session::getBlendMode() noexcept {
    const std::unique_ptr<char, decltype(&std::free)> text(haylen_js_xr_blend_mode(static_cast<double>(id)), &std::free);
    const std::string_view name(text.get());
    if (name == "additive") {
        return haylen::xr::SessionClient::BlendMode::Additive;
    }

    return name == "alpha-blend" ? haylen::xr::SessionClient::BlendMode::AlphaBlend : haylen::xr::SessionClient::BlendMode::Opaque;
}

void Session::setBlendMode(haylen::xr::SessionClient::BlendMode mode) {
    if (mode != getBlendMode()) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "WebXR mixes the views with the world in the one blend mode of the device, which the browser picks.");
    }
}

// The browser makes the anchor a moment later, and until then the engine keeps it where the app put it.
std::uint64_t Session::addAnchor(const haylen::xr::SessionClient::Pose& pose) {
    const std::array<float, 7> numbers{pose.position.x, pose.position.y, pose.position.z, pose.orientation.x, pose.orientation.y, pose.orientation.z, pose.orientation.w};
    const double key = haylen_js_xr_add_anchor(static_cast<double>(id), numbers.data());
    if (key == 0.0) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The session of WebXR has no feature \"anchors\", so the engine keeps its anchors where the app put them. Name \"anchors\" among the optional features of the session.");
    }

    if (key < 0.0) {
        throw core::ContractError(HAYLEN_RESULT_FAILED, "The browser makes anchors of WebXR only inside a frame of the session.");
    }

    return static_cast<std::uint64_t>(key);
}

void Session::removeAnchor(std::uint64_t anchor) {
    if (haylen_js_xr_remove_anchor(static_cast<double>(id), static_cast<double>(anchor)) == 0) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The session of WebXR has no anchor " + std::to_string(anchor) + ".");
    }
}

// The page answers 0 for a session without the feature "hitTest" or a ray that meets none of the kinds that a browser finds, planes, points and meshes, and -1 outside an animation frame of the session.
std::uint64_t Session::addHitTest(const haylen::xr::SessionClient::HitTest& test) {
    const std::array<float, 6> numbers{test.origin.x, test.origin.y, test.origin.z, test.direction.x, test.direction.y, test.direction.z};
    const std::string space(core::EnumNames<haylen::xr::SessionClient::Space>::name(test.space));
    const double key = haylen_js_xr_add_hit_test(static_cast<double>(id), space.c_str(), numbers.data(), static_cast<int>(test.kinds));
    if (key == 0.0) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The session of WebXR has no feature \"hitTest\", or the ray meets only the depth, which a browser does not find. Name \"hitTest\" among the optional features of the session, and let the ray meet planes, points or meshes.");
    }

    if (key < 0.0) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The session of WebXR starts hit tests only while its frames run.");
    }

    return static_cast<std::uint64_t>(key);
}

void Session::removeHitTest(std::uint64_t test) {
    if (haylen_js_xr_remove_hit_test(static_cast<double>(id), static_cast<double>(test)) == 0) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The session of WebXR has no hit test " + std::to_string(test) + ".");
    }
}

std::uint64_t Session::getNative(std::string_view) {
    throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, "The session of WebXR lives on the page, so it has no handles in the engine. The web module of a plugin reaches it through \"context.xr\".");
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

void Session::setDepthRange(float nearPlane, float farPlane) noexcept {
    haylen_js_xr_set_depth_range(static_cast<double>(id), nearPlane, farPlane);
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

// WebXR gives a page no models of the controllers, so they show the model of Haylen.
void Session::requestModels(std::span<const HaylenString>) noexcept {}

std::uint32_t Session::getModelCount() noexcept {
    return 0;
}

haylen::xr::SessionClient::Model Session::getModel(std::uint32_t) {
    throw core::ContractError(HAYLEN_RESULT_INVALID, "WebXR has no models of controllers.");
}

std::span<const std::byte> Session::getModelData(std::uint64_t) {
    throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, "WebXR has no models of controllers.");
}

std::string_view Session::getModelNodeName(std::uint64_t, std::uint32_t) {
    throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, "WebXR has no models of controllers.");
}

haylen::xr::SessionClient::ModelNode Session::getModelNode(std::uint64_t, std::uint32_t) {
    throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, "WebXR has no models of controllers.");
}

// WebXR has no actions of its own, so the controllers reach the actions through the controls of their sources of input.
std::uint32_t Session::getActionCount() noexcept {
    return 0;
}

std::string_view Session::getActionName(std::uint32_t) {
    throw core::ContractError(HAYLEN_RESULT_INVALID, "WebXR reads no actions of the app itself.");
}

haylen::xr::SessionClient::ActionState Session::getActionState(std::uint32_t) {
    throw core::ContractError(HAYLEN_RESULT_INVALID, "WebXR reads no actions of the app itself.");
}

} // namespace haylen::platform::web::xr
