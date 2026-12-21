#include <emscripten/emscripten.h>

#include <cstddef>
#include <cstdint>
#include <span>

#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/Output.hpp"
#include "haylen/platform/PeerConnectionClient.hpp"
#include "haylen/platform/PeerConnectionsClient.hpp"
#include "haylen/platform/WebSocketConnectionClient.hpp"
#include "haylen/platform/WebSocketsClient.hpp"
#include "platform/BoundaryGuard.hpp"
#include "platform/Player.hpp"
#include "platform/Process.hpp"
#include "platform/SystemStateService.hpp"
#include "platform/web/BrowserAudioOutput.hpp"
#include "platform/web/BrowserPeerConnections.hpp"
#include "platform/web/BrowserWebSockets.hpp"
#include "platform/web/BrowserWebTransports.hpp"
#include "platform/web/WebAccessibilitySettings.hpp"
#include "platform/web/WebBattery.hpp"
#include "platform/web/WebBridge.hpp"
#include "platform/web/WebEditor.hpp"
#include "platform/web/WebLanguages.hpp"
#include "platform/web/WebMain.hpp"
#include "platform/web/WebNetwork.hpp"
#include "platform/web/WebOutputs.hpp"
#include "platform/web/WebPage.hpp"
#include "platform/web/WebStoreFiles.hpp"
#include "platform/web/WebStreams.hpp"
#include "platform/web/WebTextInput.hpp"
#include "platform/web/WebTheme.hpp"
#include "platform/web/WebTimeZone.hpp"

// The entry points of the module, which the engine side of `platform/web/haylen-runtime.js` calls, on the page or in the worker of the Worker mode. Each one runs through the guard of the entries, and the ones that reach state reach the instance that the process keeps for it, since a call of the page carries no data pointer.
extern "C" {

EMSCRIPTEN_KEEPALIVE void haylen_web_answer_gated_call(double id, const char* json) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::WebPage>().answerGatedCall(id, json); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_visibility(int visible) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::WebPage::setVisible(visible != 0); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_page_hidden() {
    haylen::platform::BoundaryGuard::run(__func__, [] { haylen::platform::WebPage::hide(); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_displays_changed() {
    haylen::platform::BoundaryGuard::run(__func__, [] { haylen::platform::Player::postEvent({.type = haylen::platform::Event::Type::DisplaysChanged}); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_reserve_insets(const char* key, float left, float top, float right, float bottom) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getNativeViews().reserveInsets(key, {.left = left, .top = top, .right = right, .bottom = bottom}); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_release_insets(const char* key) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getNativeViews().releaseInsets(key); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_cover_app() {
    haylen::platform::BoundaryGuard::run(__func__, [] { haylen::platform::Process::getCurrent().getNativeViews().coverApp(); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_uncover_app() {
    haylen::platform::BoundaryGuard::run(__func__, [] { haylen::platform::Process::getCurrent().getNativeViews().uncoverApp(); });
}

// The page reads the scrolls of the wheels and trackpads over the canvas with their units, which SDL leaves out. The modifiers are the bits of shift, control, alt and the super key, from the lowest.
EMSCRIPTEN_KEEPALIVE void haylen_web_scroll(float x, float y, int precise, int modifiers) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::WebMain::scroll({x, y}, precise != 0, modifiers); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_text_edited(double field, double revision, const char* text, int selectionStart, int selectionEnd, int compositionStart, int compositionEnd) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::WebTextInput::receiveEdit(field, revision, text, selectionStart, selectionEnd, compositionStart, compositionEnd); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_text_action(double field, int action) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::WebTextInput::receiveAction(field, action); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_text_autofilled(double field, const char* text) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::WebTextInput::receiveAutofill(field, text); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_keyboard(float x, float y, float width, float height) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::WebTextInput::receiveKeyboard(x, y, width, height); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_network(int online) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::WebNetwork::report(online != 0); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_theme(int dark) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::WebTheme::report(dark != 0); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_languages(const char* json) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::WebLanguages::report(json); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_accessibility(double textScale, int reducedMotion, int highContrast, int reducedTransparency, const char* forcedColors) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::WebAccessibilitySettings::report(textScale, reducedMotion != 0, highContrast != 0, reducedTransparency != 0, forcedColors); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_battery(double level, int charging, int full) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::WebBattery::report(level, charging != 0, full != 0); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_time_zone(const char* zone) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::WebTimeZone::report(zone); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_open_link(const char* url) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getSystemState().reportLink(url); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_accessibility_action(double element, int action, int selectionStart, int selectionEnd, const char* text) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getSystemState().reportAccessibilityAction({.element = static_cast<std::uint64_t>(element), .action = static_cast<haylen::platform::AccessibilityElement::Action>(action), .selectionStart = static_cast<std::uint32_t>(selectionStart), .selectionEnd = static_cast<std::uint32_t>(selectionEnd), .text = text}); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_resolve(double call, int ok, const char* json, const std::uint32_t* buffers, int count) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::WebBridge::resolve(call, ok != 0, json, buffers, count); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_emit(const char* event, const char* json, const std::uint32_t* buffers, int count, int flags) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::WebBridge::emit(event, json, buffers, count, flags); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_finish_screen(double id, int ok, const char* json, const std::uint32_t* buffers, int count) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::WebBridge::finishScreen(id, ok != 0, json, buffers, count); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_restore_screen(const char* plugin, const char* screen, const char* state, int ok, const char* json, const std::uint32_t* buffers, int count) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::WebBridge::restoreScreen(plugin, screen, state, ok != 0, json, buffers, count); });
}

EMSCRIPTEN_KEEPALIVE void* haylen_web_open_video_stream(const char* plugin, const char* name) {
    return haylen::platform::BoundaryGuard::run(__func__, nullptr, [&] { return haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::WebStreams>().openVideoStream(plugin, name); });
}

EMSCRIPTEN_KEEPALIVE int haylen_web_push_video_frame(void* stream, const std::uint8_t* pixels, int width, int height, double timestamp) {
    return haylen::platform::BoundaryGuard::run(__func__, -1, [&] { return haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::WebStreams>().pushVideoFrame(stream, pixels, width, height, timestamp); });
}

EMSCRIPTEN_KEEPALIVE void* haylen_web_open_audio_stream(const char* plugin, const char* name, int sampleRate, int channels, int capacityFrames) {
    return haylen::platform::BoundaryGuard::run(__func__, nullptr, [&] { return haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::WebStreams>().openAudioStream(plugin, name, sampleRate, channels, capacityFrames); });
}

EMSCRIPTEN_KEEPALIVE int haylen_web_push_audio_frames(void* stream, const float* samples, int frames) {
    return haylen::platform::BoundaryGuard::run(__func__, -1, [&] { return haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::WebStreams>().pushAudioFrames(stream, samples, frames); });
}

EMSCRIPTEN_KEEPALIVE int haylen_web_audio_stream_room(void* stream) {
    return haylen::platform::BoundaryGuard::run(__func__, 0, [&] { return haylen::platform::WebStreams::getAudioStreamRoom(stream); });
}

EMSCRIPTEN_KEEPALIVE const char* haylen_web_stream_error() {
    return haylen::platform::BoundaryGuard::run(__func__, "", [] { return haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::WebStreams>().getLastError(); });
}

EMSCRIPTEN_KEEPALIVE int haylen_web_edit(const char* operations, const std::uint32_t* buffers, int count) {
    return haylen::platform::BoundaryGuard::run(__func__, -1, [&] { return haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::WebEditor>().edit(operations, buffers, count); });
}

EMSCRIPTEN_KEEPALIVE int haylen_web_clear_files() {
    return haylen::platform::BoundaryGuard::run(__func__, -1, [] { return haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::WebEditor>().clearFiles(); });
}

EMSCRIPTEN_KEEPALIVE int haylen_web_apply_changes(double request) {
    return haylen::platform::BoundaryGuard::run(__func__, -1, [&] { return haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::WebEditor>().applyChanges(request); });
}

EMSCRIPTEN_KEEPALIVE int haylen_web_run_files(double request) {
    return haylen::platform::BoundaryGuard::run(__func__, -1, [&] { return haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::WebEditor>().runFiles(request); });
}

EMSCRIPTEN_KEEPALIVE int haylen_web_load_zip(double request, const std::uint8_t* bytes, int size) {
    return haylen::platform::BoundaryGuard::run(__func__, -1, [&] { return haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::WebEditor>().loadZip(request, bytes, size); });
}

EMSCRIPTEN_KEEPALIVE int haylen_web_stop() {
    return haylen::platform::BoundaryGuard::run(__func__, -1, [] { return haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::WebEditor>().stopApp(); });
}

EMSCRIPTEN_KEEPALIVE const char* haylen_web_editor_error() {
    return haylen::platform::BoundaryGuard::run(__func__, "", [] { return haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::WebEditor>().getLastError(); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_inspect(double request, const char* path) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::WebEditor>().inspect(request, path); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_console(double id, const char* line) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::WebEditor>().runConsoleLine(id, line); });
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
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::audio::BrowserAudioOutput::render(playback, samples, static_cast<std::uint32_t>(frames)); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_audio_failed(void* playback, const char* reason) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::audio::BrowserAudioOutput::fail(playback, reason); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_socket_opened(int id, const char* protocol) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::net::BrowserWebSockets>().report(id, {.kind = haylen::platform::WebSocketsClient::EventKind::Opened, .text = protocol}); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_socket_received(int id, const char* data, int size, int binary) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::net::BrowserWebSockets>().report(id, {.kind = haylen::platform::WebSocketsClient::EventKind::Received, .data = std::as_bytes(std::span(data, static_cast<std::size_t>(size))), .message = binary != 0 ? haylen::platform::WebSocketConnectionClient::MessageKind::Binary : haylen::platform::WebSocketConnectionClient::MessageKind::Text}); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_socket_closed(int id, int code, const char* reason) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::net::BrowserWebSockets>().report(id, {.kind = haylen::platform::WebSocketsClient::EventKind::Closed, .code = code, .text = reason}); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_socket_failed(int id, const char* message) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::net::BrowserWebSockets>().report(id, {.kind = haylen::platform::WebSocketsClient::EventKind::Failed, .text = message}); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_peer_signal(int id, const char* text) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::BrowserPeerConnections>().report(id, {.kind = haylen::platform::PeerConnectionsClient::EventKind::Signal, .text = text}); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_peer_opened(int id) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::BrowserPeerConnections>().report(id, {.kind = haylen::platform::PeerConnectionsClient::EventKind::Opened}); });
}

// The page hands the bytes of a message as a table of one address and one size, which stay valid while the call runs.
EMSCRIPTEN_KEEPALIVE void haylen_web_peer_received(int id, int channel, const std::uint32_t* buffers, int) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::BrowserPeerConnections>().report(id, {.kind = haylen::platform::PeerConnectionsClient::EventKind::Received, .channel = static_cast<haylen::platform::PeerConnectionClient::Channel>(channel), .data = std::span(reinterpret_cast<const std::byte*>(static_cast<std::uintptr_t>(buffers[0])), buffers[1])}); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_peer_measured(int id, double roundTrip) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::BrowserPeerConnections>().report(id, {.kind = haylen::platform::PeerConnectionsClient::EventKind::Measured, .roundTrip = roundTrip}); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_peer_failed(int id, const char* message) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::BrowserPeerConnections>().report(id, {.kind = haylen::platform::PeerConnectionsClient::EventKind::Failed, .text = message}); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_peer_closed(int id) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::BrowserPeerConnections>().report(id, {.kind = haylen::platform::PeerConnectionsClient::EventKind::Closed}); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_transport_opened(int id, int maxDatagramSize) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::BrowserWebTransports>().report(id, {.kind = haylen::platform::WebTransportsClient::EventKind::Opened, .maxDatagramSize = static_cast<std::uint32_t>(maxDatagramSize)}); });
}

// The page hands the bytes that arrived as a table of one address and one size, which stay valid while the call runs.
EMSCRIPTEN_KEEPALIVE void haylen_web_transport_received(int id, int stream, const std::uint32_t* buffers, int) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::BrowserWebTransports>().report(id, {.kind = haylen::platform::WebTransportsClient::EventKind::Received, .stream = static_cast<haylen::platform::WebTransportConnectionClient::Stream>(stream), .data = std::span(reinterpret_cast<const std::byte*>(static_cast<std::uintptr_t>(buffers[0])), buffers[1])}); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_transport_measured(int id, double roundTrip) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::BrowserWebTransports>().report(id, {.kind = haylen::platform::WebTransportsClient::EventKind::Measured, .roundTrip = roundTrip}); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_transport_failed(int id, const char* message) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::BrowserWebTransports>().report(id, {.kind = haylen::platform::WebTransportsClient::EventKind::Failed, .text = message}); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_transport_closed(int id, const char* reason) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::BrowserWebTransports>().report(id, {.kind = haylen::platform::WebTransportsClient::EventKind::Closed, .text = reason}); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_store_received(int request, const std::uint8_t* bytes, int size, int ok) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::WebStoreFiles::receive(static_cast<std::uint32_t>(request), {bytes, static_cast<std::size_t>(size)}, ok != 0); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_store_refused(int quota, const char* message) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::WebStoreFiles::refuse(quota != 0, message); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_output_canvas(int number, int width, int height, float scale) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::WebOutputs>().receiveCanvas(static_cast<std::uint32_t>(number), width, height, scale); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_output_ended(int number, int ending, const char* reason) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::WebOutputs>().receiveEnding(static_cast<std::uint32_t>(number), static_cast<haylen::platform::Output::Ending>(ending), reason); });
}

EMSCRIPTEN_KEEPALIVE void haylen_web_output_pointer(int number, int kind, float x, float y, int button, float scrollX, float scrollY) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::WebOutputs>().receivePointer(static_cast<std::uint32_t>(number), kind, {x, y}, button, {scrollX, scrollY}); });
}
}
