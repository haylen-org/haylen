#pragma once

#include "haylen/math/Vec2.hpp"
#include "runtime/sdl/Runtime.hpp"

namespace haylen::platform::web {

// Starts the web runtime in the mode of its page: on the page, where the platform layer of SDL reads the document, or in a dedicated worker, the Worker mode, whose page posts what it reads, as the page names it with `Module.haylen.hosting`.
class Main final {
  public:
    [[nodiscard]] static int run(int argc, char** argv);

    // Queues a scroll that the page read over the canvas for the runtime of SDL, with the modifiers as the bits of shift, control, alt and the super key, at the time stamp of its event in milliseconds of the page.
    static void scroll(math::Vec2 value, bool precise, int modifiers, double milliseconds);

    // Sizes the drawable of the window of SDL again by the pixels that the page counts under the canvas.
    static void followCanvas();

    // Takes the modifiers of the event of the page that SDL hears next, as the bits of shift, control, alt and the super key.
    static void correctModifiers(int modifiers) noexcept;

  private:
    [[nodiscard]] static sdl::Runtime::Parts getPageParts();
};

} // namespace haylen::platform::web
