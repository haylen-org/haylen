#include "runtime/web/Outputs.hpp"

#include <emscripten/emscripten.h>

#include <cmath>
#include <cstddef>
#include <string>
#include <utility>

#include "runtime/Player.hpp"

// clang-format off
EM_JS_DEPS(haylen_web_outputs, "$specialHTMLTargets");

EM_JS(void, haylen_js_open_output, (int number, const char* display, const char* title, int fullscreen, int width, int height), {
    Module.haylenRuntime.page.openOutput(number, UTF8ToString(display), UTF8ToString(title), fullscreen !== 0, width, height);
});

EM_JS(void, haylen_js_close_output, (int number), {
    delete specialHTMLTargets["!haylen-output-" + number];
    Module.haylenRuntime.page.closeOutput(number);
});

EM_JS(void, haylen_js_name_output_canvas, (int number), {
    specialHTMLTargets["!haylen-output-" + number] = Module.haylenRuntime.page.outputCanvas(number);
});
// clang-format on

namespace haylen::platform::web {

void Outputs::open(std::uint32_t number, std::string_view display, const Output::Options& options, int sampleCount) {
    entries[number] = {.canvas = "!haylen-output-" + std::to_string(number), .sampleCount = sampleCount};
    haylen_js_open_output(static_cast<int>(number), std::string(display).c_str(), options.title.c_str(), options.fullscreen ? 1 : 0, static_cast<int>(std::lround(options.size.x)), static_cast<int>(std::lround(options.size.y)));
}

void Outputs::close(std::uint32_t number) {
    if (entries.erase(number) > 0) {
        haylen_js_close_output(static_cast<int>(number));
    }
}

OutputReport Outputs::getReport(std::uint32_t number) const {
    const auto found = entries.find(number);
    return found != entries.end() ? found->second.report : OutputReport{.ending = Output::Ending::App};
}

// The WebGPU device finds the canvas of the window of the output under a name of its own, since it lives in the document of that window.
void Outputs::receiveCanvas(std::uint32_t number, int width, int height, float scale) {
    const auto found = entries.find(number);
    if (found == entries.end() || found->second.report.ending) {
        return;
    }

    Entry& entry = found->second;
    if (!entry.report.surface) {
        haylen_js_name_output_canvas(static_cast<int>(number));
    }

    entry.report.surface = gpu::Surface{.kind = gpu::SurfaceKind::WebCanvas, .canvas = entry.canvas, .size = {.width = width, .height = height, .windowWidth = width, .windowHeight = height}, .sampleCount = entry.sampleCount};
    entry.report.pixelDensity = scale;
    Player::postEvent({.type = Event::Type::OutputChanged, .output = number});
}

void Outputs::receiveEnding(std::uint32_t number, Output::Ending ending, std::string reason) {
    const auto found = entries.find(number);
    if (found == entries.end() || found->second.report.ending) {
        return;
    }

    found->second.report = {.ending = ending, .reason = std::move(reason)};
    Player::postEvent({.type = Event::Type::OutputChanged, .output = number});
}

void Outputs::receivePointer(std::uint32_t number, int kind, math::Vec2 position, int button, math::Vec2 scroll) const {
    if (!entries.contains(number)) {
        return;
    }

    // A move names no button, so it carries the left one, which the engine reads of no move.
    const input::MouseButton pressed = button < 0 || static_cast<std::size_t>(button) >= kButtons.size() ? input::MouseButton::Left : kButtons.at(static_cast<std::size_t>(button));
    Player::postEvent({.type = kPointerTypes.at(static_cast<std::size_t>(kind)), .mouseButton = pressed, .position = position, .scroll = scroll, .output = number});
}

} // namespace haylen::platform::web
