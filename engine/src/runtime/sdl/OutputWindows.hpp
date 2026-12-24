#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_metal.h>
#include <SDL3/SDL_video.h>

#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Display.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/Output.hpp"
#include "platform/OutputReport.hpp"
#include "runtime/sdl/GlContext.hpp"
#include "runtime/sdl/OutputPlacement.hpp"

namespace haylen::platform::sdl {

class Window;

// The windows of the outputs of the app on the other displays of a desktop, which SDL opens there for the graphics API of the window of the app, with the context of the window of the app drawing into them under OpenGL. Each one covers its display or sits in the middle of it, follows its size and its scale, ends when the person closes it, and hands the pointer over it to its output. A window that ended hides until the output closes, so the GPU device lets go of its swapchain before the window goes. Everything runs on the main thread, which is the frame thread of SDL.
class OutputWindows final {
  public:
    // The window of an output as the platform follows it: the window of the system, as `NativeWindow::getHandle` names the one of the app, or null where the system names none, such as a Wayland window, its size in pixels and the pixels in each of its points.
    struct Followed {
        void* handle = nullptr;
        math::Vec2 pixels{};
        float pixelDensity = 1.0F;
    };

    // The parts of the platform that follow the window of each output, as `Runtime::Parts` names them.
    struct Followers {
        std::function<void(std::uint32_t output, const Followed& window)> follow;
        std::function<void(std::uint32_t output)> release;
    };

    explicit OutputWindows(Followers value) : followers(std::move(value)) {}
    OutputWindows(const OutputWindows&) = delete;
    OutputWindows& operator=(const OutputWindows&) = delete;
    ~OutputWindows();

    void open(std::uint32_t number, const Display& display, const Output::Options& options, const Window& main);
    void close(std::uint32_t number) noexcept;
    void closeAll() noexcept;
    [[nodiscard]] OutputReport getReport(std::uint32_t number) const;

    // Draws into the windows through the context that took the place of the lost one of the window of the app.
    void renewGlContexts(const GlContext& context);

    // Whether a window of an output holds the keyboard, which the window of the app then does not lose to another app.
    [[nodiscard]] bool holdsFocus() const noexcept;

    // Takes the events of the windows of outputs, which belong to their outputs, with the modifiers held as the event came, and returns whether the event was one of them.
    [[nodiscard]] bool handle(const SDL_Event& event, SDL_Keymod modifiers);

  private:
    struct Entry {
        std::uint32_t number = 0;
        SDL_Window* window = nullptr;
        SDL_MetalView view = nullptr;
        std::unique_ptr<GlContext> gl{};
        OutputPlacement placement{false};
        OutputReport report{};
    };

    [[nodiscard]] Entry* findWindow(SDL_WindowID id) noexcept;
    [[nodiscard]] Entry* findNumber(std::uint32_t number) noexcept;
    void destroy(Entry& entry) noexcept;
    void refresh(Entry& entry);
    void end(Entry& entry, Output::Ending ending);
    void handleWindow(Entry& entry, const SDL_Event& event);
    static void handlePointer(const Entry& entry, const SDL_Event& event, SDL_Keymod modifiers);

    Followers followers;
    std::vector<Entry> entries;
};

} // namespace haylen::platform::sdl
