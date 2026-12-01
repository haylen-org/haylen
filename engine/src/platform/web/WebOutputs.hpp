#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>

#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/Output.hpp"
#include "platform/Host.hpp"

namespace haylen::platform {

// The outputs of the app on the other screens of a browser, which `platform/web/haylen-page.js` shows in windows that it opens on their screens, each with a canvas that the WebGPU device presents into. The page reports the canvas as it comes and changes size, the end of its window and the pointer over it.
class WebOutputs final {
  public:
    // Opens the window of an output for a canvas of the sample count, which only the WebGPU device draws into, since a WebGL2 context belongs to its one canvas.
    static void open(std::uint32_t number, std::string_view display, const Output::Options& options, int sampleCount);
    static void close(std::uint32_t number);
    [[nodiscard]] static Host::OutputReport getReport(std::uint32_t number);

    // What the page reports of the window of an output.
    static void receiveCanvas(std::uint32_t number, int width, int height, float scale);
    static void receiveEnding(std::uint32_t number, Output::Ending ending, std::string reason);

    // The kinds of pointer events are a press, a release, a move and a scroll, in that order, with the button as the browser numbers it.
    static void receivePointer(std::uint32_t number, int kind, math::Vec2 position, int button, math::Vec2 scroll);

  private:
    struct Entry {
        std::string canvas{};
        int sampleCount = 1;
        Host::OutputReport report{};
    };

    static constexpr std::array<Event::Type, 4> kPointerTypes{Event::Type::MouseDown, Event::Type::MouseUp, Event::Type::MouseMove, Event::Type::MouseScroll};

    static std::unordered_map<std::uint32_t, Entry>& entries;
};

} // namespace haylen::platform
