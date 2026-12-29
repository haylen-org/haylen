#include <emscripten/emscripten.h>

#include <cstddef>
#include <cstdint>
#include <span>

#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/platform/BoundaryGuard.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/NativeViewsClient.hpp"
#include "haylen/platform/Output.hpp"
#include "haylen/platform/PeerConnectionClient.hpp"
#include "haylen/platform/PeerConnectionsClient.hpp"
#include "haylen/platform/WebSocketConnectionClient.hpp"
#include "haylen/platform/WebSocketsClient.hpp"
#include "platform/SystemStateService.hpp"
#include "runtime/Player.hpp"
#include "runtime/Process.hpp"
#include "runtime/web/AccessibilitySettings.hpp"
#include "runtime/web/AudioOutput.hpp"
#include "runtime/web/Battery.hpp"
#include "runtime/web/Bridge.hpp"
#include "runtime/web/Editor.hpp"
#include "runtime/web/Languages.hpp"
#include "runtime/web/Main.hpp"
#include "runtime/web/NativeListeners.hpp"
#include "runtime/web/NativeViews.hpp"
#include "runtime/web/Network.hpp"
#include "runtime/web/Outputs.hpp"
#include "runtime/web/Page.hpp"
#include "runtime/web/PageFiles.hpp"
#include "runtime/web/PeerConnections.hpp"
#include "runtime/web/StoreFiles.hpp"
#include "runtime/web/Streams.hpp"
#include "runtime/web/TextInput.hpp"
#include "runtime/web/Theme.hpp"
#include "runtime/web/TimeZone.hpp"
#include "runtime/web/WebSockets.hpp"
#include "runtime/web/WebTransports.hpp"
#include "runtime/web/xr/Runtime.hpp"

// The entry points of the module, which the engine side of `platform/web/haylen-runtime.js` calls, on the page or in the worker of the Worker mode. Each one runs through the guard of the entries, and the ones that reach state reach the instance that the process keeps for it, since a call of the page carries no data pointer.
extern "C" {

EMSCRIPTEN_KEEPALIVE void haylen_web_answer_gated_call(double id, const char* json) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::web::Page>().answerGatedCall(id, json); });
}

// The page tells whether the pointer that it locked reports the raw movement of the mouse at every change of the lock.
EMSCRIPTEN_KEEPALIVE void haylen_web_raw_mouse(int raw) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::web::Page>().setRawMouse(raw != 0); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_visibility(int visible) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::web::Page::setVisible(visible != 0); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_page_hidden() {
    haylen::platform::BoundaryGuard::run(__func__, [] { haylen::platform::web::Page::hide(); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_displays_changed() {
    haylen::platform::BoundaryGuard::run(__func__, [] { haylen::platform::Player::postEvent({.type = haylen::platform::Event::Type::DisplaysChanged}); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_reserve_insets(const char* key, float left, float top, float right, float bottom) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getNativeOverlays().reserveInsets(key, {.left = left, .top = top, .right = right, .bottom = bottom}); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_release_insets(const char* key) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getNativeOverlays().releaseInsets(key); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_cover_app() {
    haylen::platform::BoundaryGuard::run(__func__, [] { haylen::platform::Process::getCurrent().getNativeOverlays().coverApp(); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_uncover_app() {
    haylen::platform::BoundaryGuard::run(__func__, [] { haylen::platform::Process::getCurrent().getNativeOverlays().uncoverApp(); });
}

// The page reads the scrolls of the wheels and trackpads over the canvas with their units, which SDL leaves out, and their time stamps. The modifiers are the bits of shift, control, alt and the super key, from the lowest.
EMSCRIPTEN_KEEPALIVE void haylen_web_scroll(float x, float y, int precise, int modifiers, double milliseconds) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::web::Main::scroll({x, y}, precise != 0, modifiers, milliseconds); });
}

// The page tells that the pixels under the canvas changed, or that SDL sized the canvas again, once SDL heard the resize.
EMSCRIPTEN_KEEPALIVE void haylen_web_canvas_resized() {
    haylen::platform::BoundaryGuard::run(__func__, [] { haylen::platform::web::Main::followCanvas(); });
}

// The page hands the modifiers of each event of a key or a pointer that goes on to SDL, as the bits of a scroll, right before SDL hears it.
EMSCRIPTEN_KEEPALIVE void haylen_web_modifiers(int modifiers) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::web::Main::correctModifiers(modifiers); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_text_edited(double field, double revision, const char* text, int selectionStart, int selectionEnd, int compositionStart, int compositionEnd) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::web::TextInput::receiveEdit(field, revision, text, selectionStart, selectionEnd, compositionStart, compositionEnd); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_text_action(double field, int action) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::web::TextInput::receiveAction(field, action); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_text_autofilled(double field, const char* text) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::web::TextInput::receiveAutofill(field, text); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_keyboard(float x, float y, float width, float height) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::web::TextInput::receiveKeyboard(x, y, width, height); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_network(int online) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::web::Network::report(online != 0); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_theme(int dark) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::web::Theme::report(dark != 0); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_languages(const char* json) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::web::Languages::report(json); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_accessibility(double textScale, int reducedMotion, int highContrast, int reducedTransparency, const char* forcedColors) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::web::AccessibilitySettings::report(textScale, reducedMotion != 0, highContrast != 0, reducedTransparency != 0, forcedColors); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_battery(double level, int charging, int full) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::web::Battery::report(level, charging != 0, full != 0); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_time_zone(const char* zone) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::web::TimeZone::report(zone); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_open_link(const char* url) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getSystemState().reportLink(url); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_open_file(const char* name, const std::uint32_t* buffers, int count) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::web::PageFiles::open(name, buffers, count); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_drop_files(const char* names, const std::uint32_t* buffers, int count, float x, float y) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::web::PageFiles::drop(names, buffers, count, {x, y}); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_accessibility_action(std::uint64_t element, int action, int selectionStart, int selectionEnd, const char* text) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getSystemState().reportAccessibilityAction({.element = element, .action = static_cast<haylen::platform::AccessibilityElement::Action>(action), .selectionStart = static_cast<std::uint32_t>(selectionStart), .selectionEnd = static_cast<std::uint32_t>(selectionEnd), .text = text}); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_resolve(double call, int ok, const char* json, const std::uint32_t* buffers, int count) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::web::Bridge::resolve(call, ok != 0, json, buffers, count); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_emit(const char* event, const char* json, const std::uint32_t* buffers, int count, int flags) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::web::Bridge::emit(event, json, buffers, count, flags); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_add_listener(const char* event) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::web::NativeListeners>().add(event); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_remove_listener(const char* event) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::web::NativeListeners>().remove(event); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_finish_screen(double id, int ok, const char* json, const std::uint32_t* buffers, int count) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::web::Bridge::finishScreen(id, ok != 0, json, buffers, count); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_restore_screen(const char* plugin, const char* screen, const char* state, int ok, const char* json, const std::uint32_t* buffers, int count) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::web::Bridge::restoreScreen(plugin, screen, state, ok != 0, json, buffers, count); });
}

EMSCRIPTEN_KEEPALIVE void* haylen_web_open_video_stream(const char* plugin, const char* name) {
    return haylen::platform::BoundaryGuard::run(__func__, nullptr, [&] { return haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::web::Streams>().openVideoStream(plugin, name); });
}

EMSCRIPTEN_KEEPALIVE int haylen_web_push_video_frame(void* stream, const std::uint8_t* pixels, int width, int height, double timestamp) {
    return haylen::platform::BoundaryGuard::run(__func__, -1, [&] { return haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::web::Streams>().pushVideoFrame(stream, pixels, width, height, timestamp); });
}

EMSCRIPTEN_KEEPALIVE int haylen_web_push_gpu_video_frame(void* stream, std::uint32_t frame, int width, int height, double timestamp) {
    return haylen::platform::BoundaryGuard::run(__func__, -1, [&] { return haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::web::Streams>().pushGpuVideoFrame(stream, frame, width, height, timestamp); });
}

EMSCRIPTEN_KEEPALIVE int haylen_web_video_stream_takes_frames(void* stream) {
    return haylen::platform::BoundaryGuard::run(__func__, 0, [&] { return haylen::platform::web::Streams::takesVideoFrames(stream); });
}

EMSCRIPTEN_KEEPALIVE void* haylen_web_open_audio_stream(const char* plugin, const char* name, int sampleRate, int channels, int capacityFrames) {
    return haylen::platform::BoundaryGuard::run(__func__, nullptr, [&] { return haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::web::Streams>().openAudioStream(plugin, name, sampleRate, channels, capacityFrames); });
}

EMSCRIPTEN_KEEPALIVE int haylen_web_push_audio_frames(void* stream, const float* samples, int frames) {
    return haylen::platform::BoundaryGuard::run(__func__, -1, [&] { return haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::web::Streams>().pushAudioFrames(stream, samples, frames); });
}

EMSCRIPTEN_KEEPALIVE int haylen_web_audio_stream_room(void* stream) {
    return haylen::platform::BoundaryGuard::run(__func__, 0, [&] { return haylen::platform::web::Streams::getAudioStreamRoom(stream); });
}

EMSCRIPTEN_KEEPALIVE const char* haylen_web_stream_error() {
    return haylen::platform::BoundaryGuard::run(__func__, "", [] { return haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::web::Streams>().getLastError(); });
}

EMSCRIPTEN_KEEPALIVE int haylen_web_edit(const char* operations, const std::uint32_t* buffers, int count) {
    return haylen::platform::BoundaryGuard::run(__func__, -1, [&] { return haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::web::Editor>().edit(operations, buffers, count); });
}

EMSCRIPTEN_KEEPALIVE int haylen_web_clear_files() {
    return haylen::platform::BoundaryGuard::run(__func__, -1, [] { return haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::web::Editor>().clearFiles(); });
}

EMSCRIPTEN_KEEPALIVE int haylen_web_apply_changes(double request) {
    return haylen::platform::BoundaryGuard::run(__func__, -1, [&] { return haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::web::Editor>().applyChanges(request); });
}

EMSCRIPTEN_KEEPALIVE int haylen_web_run_files(double request) {
    return haylen::platform::BoundaryGuard::run(__func__, -1, [&] { return haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::web::Editor>().runFiles(request); });
}

EMSCRIPTEN_KEEPALIVE int haylen_web_load_zip(double request, const std::uint8_t* bytes, int size) {
    return haylen::platform::BoundaryGuard::run(__func__, -1, [&] { return haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::web::Editor>().loadZip(request, bytes, size); });
}

EMSCRIPTEN_KEEPALIVE int haylen_web_stop() {
    return haylen::platform::BoundaryGuard::run(__func__, -1, [] { return haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::web::Editor>().stopApp(); });
}

EMSCRIPTEN_KEEPALIVE int haylen_web_loads_plugins() {
    return haylen::platform::BoundaryGuard::run(__func__, 0, [] { return haylen::platform::web::Editor::loadsPlugins() ? 1 : 0; });
}

EMSCRIPTEN_KEEPALIVE int haylen_web_use_plugins(const char* list) {
    return haylen::platform::BoundaryGuard::run(__func__, -1, [&] { return haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::web::Editor>().usePlugins(list); });
}

EMSCRIPTEN_KEEPALIVE int haylen_web_debug(const char* message) {
    return haylen::platform::BoundaryGuard::run(__func__, -1, [&] { return haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::web::Editor>().debug(message); });
}

EMSCRIPTEN_KEEPALIVE const char* haylen_web_editor_error() {
    return haylen::platform::BoundaryGuard::run(__func__, "", [] { return haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::web::Editor>().getLastError(); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_inspect(double request, const char* path) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::web::Editor>().inspect(request, path); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_console(double id, const char* line) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::web::Editor>().runConsoleLine(id, line); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_set_paused(int paused) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Player::setPaused(paused != 0); });
}

EMSCRIPTEN_KEEPALIVE int haylen_web_paused() {
    return haylen::platform::BoundaryGuard::run(__func__, 0, [] { return haylen::platform::Player::isPaused() ? 1 : 0; });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_dispose() {
    haylen::platform::BoundaryGuard::run(__func__, [] { haylen::platform::Player::end(); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_audio_render(void* playback, float* samples, int frames) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::web::AudioOutput::render(playback, samples, static_cast<std::uint32_t>(frames)); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_audio_failed(void* playback, const char* reason) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::web::AudioOutput::fail(playback, reason); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_socket_opened(int id, const char* protocol) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::web::WebSockets>().report(id, {.kind = haylen::platform::WebSocketsClient::EventKind::Opened, .protocol = protocol}); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_socket_received(int id, const char* data, int size, int binary) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::web::WebSockets>().report(id, {.kind = haylen::platform::WebSocketsClient::EventKind::Received, .data = std::as_bytes(std::span(data, static_cast<std::size_t>(size))), .messageKind = binary != 0 ? haylen::platform::WebSocketConnectionClient::MessageKind::Binary : haylen::platform::WebSocketConnectionClient::MessageKind::Text}); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_socket_closed(int id, int code, const char* reason) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::web::WebSockets>().report(id, {.kind = haylen::platform::WebSocketsClient::EventKind::Closed, .closeCode = code, .message = reason}); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_socket_failed(int id, const char* message) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::web::WebSockets>().report(id, {.kind = haylen::platform::WebSocketsClient::EventKind::Failed, .code = "failed", .message = message}); });
}

// The page reports what happened to a native view, with the kind of its event in the order of the contract, the size its content prefers in framebuffer pixels and the texts of the event.
EMSCRIPTEN_KEEPALIVE void haylen_web_native_view_event(double id, int kind, double width, double height, const char* name, const char* data, const char* code, const char* message) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::web::NativeViews>().report(static_cast<std::uint64_t>(id), {.kind = static_cast<haylen::platform::NativeViewsClient::EventKind>(kind), .size = {static_cast<float>(width), static_cast<float>(height)}, .name = name, .data = data, .code = code, .message = message}); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_peer_signal(int id, const char* text) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::web::PeerConnections>().report(id, {.kind = haylen::platform::PeerConnectionsClient::EventKind::Signal, .text = text}); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_peer_opened(int id) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::web::PeerConnections>().report(id, {.kind = haylen::platform::PeerConnectionsClient::EventKind::Opened}); });
}

// The page hands the bytes of a message as a table of one address and one size, which stay valid while the call runs.
EMSCRIPTEN_KEEPALIVE void haylen_web_peer_received(int id, int channel, const std::uint32_t* buffers, int) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::web::PeerConnections>().report(id, {.kind = haylen::platform::PeerConnectionsClient::EventKind::Received, .channel = static_cast<haylen::platform::PeerConnectionClient::Channel>(channel), .data = std::span(reinterpret_cast<const std::byte*>(static_cast<std::uintptr_t>(buffers[0])), buffers[1])}); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_peer_measured(int id, double roundTrip) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::web::PeerConnections>().report(id, {.kind = haylen::platform::PeerConnectionsClient::EventKind::Measured, .roundTrip = roundTrip}); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_peer_failed(int id, const char* message) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::web::PeerConnections>().report(id, {.kind = haylen::platform::PeerConnectionsClient::EventKind::Failed, .code = "failed", .message = message}); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_peer_closed(int id) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::web::PeerConnections>().report(id, {.kind = haylen::platform::PeerConnectionsClient::EventKind::Closed}); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_transport_opened(int id, int maxDatagramSize) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::web::WebTransports>().report(id, {.kind = haylen::platform::WebTransportsClient::EventKind::Opened, .maxDatagramSize = static_cast<std::uint32_t>(maxDatagramSize)}); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_transport_stream_opened(int id, int stream, int bidirectional) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::web::WebTransports>().report(id, {.kind = haylen::platform::WebTransportsClient::EventKind::StreamOpened, .stream = stream, .bidirectional = bidirectional != 0}); });
}

// The page hands the bytes that arrived as a table of one address and one size, which stay valid while the call runs.
EMSCRIPTEN_KEEPALIVE void haylen_web_transport_received(int id, int stream, const std::uint32_t* buffers, int) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::web::WebTransports>().report(id, {.kind = haylen::platform::WebTransportsClient::EventKind::Received, .stream = stream, .data = std::span(reinterpret_cast<const std::byte*>(static_cast<std::uintptr_t>(buffers[0])), buffers[1])}); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_transport_finished(int id, int stream) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::web::WebTransports>().report(id, {.kind = haylen::platform::WebTransportsClient::EventKind::Finished, .stream = stream}); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_transport_reset(int id, int stream, std::uint32_t code) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::web::WebTransports>().report(id, {.kind = haylen::platform::WebTransportsClient::EventKind::Reset, .stream = stream, .closeCode = code}); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_transport_stopped(int id, int stream, std::uint32_t code) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::web::WebTransports>().report(id, {.kind = haylen::platform::WebTransportsClient::EventKind::Stopped, .stream = stream, .closeCode = code}); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_transport_datagram(int id, const std::uint32_t* buffers, int) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::web::WebTransports>().report(id, {.kind = haylen::platform::WebTransportsClient::EventKind::Datagram, .data = std::span(reinterpret_cast<const std::byte*>(static_cast<std::uintptr_t>(buffers[0])), buffers[1])}); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_transport_measured(int id, double roundTrip) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::web::WebTransports>().report(id, {.kind = haylen::platform::WebTransportsClient::EventKind::Measured, .roundTrip = roundTrip}); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_transport_failed(int id, const char* message) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::web::WebTransports>().report(id, {.kind = haylen::platform::WebTransportsClient::EventKind::Failed, .code = "failed", .message = message}); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_transport_closed(int id, std::uint32_t code, const char* reason) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::web::WebTransports>().report(id, {.kind = haylen::platform::WebTransportsClient::EventKind::Closed, .closeCode = code, .message = reason}); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_store_received(int request, const std::uint8_t* bytes, int size, int ok) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::web::StoreFiles::receive(static_cast<std::uint32_t>(request), {bytes, static_cast<std::size_t>(size)}, ok != 0); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_store_refused(int quota, const char* message) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::web::StoreFiles::refuse(quota != 0, message); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_output_canvas(int number, int width, int height, float scale) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::web::Outputs>().receiveCanvas(static_cast<std::uint32_t>(number), width, height, scale); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_output_ended(int number, int ending, const char* reason) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::web::Outputs>().receiveEnding(static_cast<std::uint32_t>(number), static_cast<haylen::platform::Output::Ending>(ending), reason); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_output_pointer(int number, int kind, float x, float y, int button, float scrollX, float scrollY) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::web::Outputs>().receivePointer(static_cast<std::uint32_t>(number), kind, {x, y}, button, {scrollX, scrollY}); });
}

// The page answers whether WebXR runs a mode, with the state and the reason by their names in the contract.
EMSCRIPTEN_KEEPALIVE void haylen_web_xr_support(double question, const char* state, const char* reason) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::web::xr::Runtime>().answer(static_cast<std::uint64_t>(question), state, reason); });
}

// The page reports what happened to a session of WebXR, with the kind and the state by their names in the contract.
EMSCRIPTEN_KEEPALIVE void haylen_web_xr_event(double session, const char* kind, const char* state, const char* message) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::web::xr::Runtime>().report(static_cast<std::uint64_t>(session), kind, state, message); });
}

// The page holds the main callbacks while a session of WebXR shows and plays every frame of the engine from the animation frames of the session.
EMSCRIPTEN_KEEPALIVE void haylen_web_xr_hold_frames(int held) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::web::xr::Runtime::holdFrames(held != 0); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_xr_play_frame() {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::web::xr::Runtime::playFrame(); });
}
}
