#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <vector>

#include "haylen/platform/NativeViewClient.hpp"

struct _XDisplay;

namespace haylen::platform::linux {

// The child windows of the native views of the engine parts of plugins on X11 in the window that shows their GUIs, the window of the app or of an output, which lie over its frames. Each frame of a view gives its child the translation and the scale of the transform of its node in whole pixels and a shape cut to the clip, the rounded corners and the regions where the GUI takes the pointer, and a view whose interaction is `none` takes an empty input shape, so the pointer reaches the window of the app through it. The children of each window stack in the order in which the GUIs drew their views, the first at the bottom. The places of a frame apply together once the frame of the engine ended, and a window whose place and order did not change crosses nothing. It lives on the frame thread.
class X11ChildWindows final {
  public:
    // The window of the output 0 of the app or of an output, or 0 while the output shows no X11 window.
    [[nodiscard]] std::uint64_t getParent(std::uint32_t output) const;

    // Follows the X11 window of an output while it lives.
    void followOutput(std::uint32_t output, unsigned long window);
    void closeOutput(std::uint32_t output);

    // Places a child in the window of its output for the frame. A child that takes no pointer, which a view whose interaction is `none` is, lets the pointer through to the window under it.
    void place(std::uint64_t window, std::uint32_t output, const NativeViewClient::Frame& frame, bool takesPointer);
    void forget(std::uint64_t window);
    void blur(std::uint32_t output) const;
    void commit();

  private:
    // Where a window lies in the pixels of the window of the app, with the parts of its shape relative to its top left.
    struct Placed {
        std::array<int, 4> bounds{};
        std::array<int, 4> clip{};
        std::array<int, 4> radii{};
        std::vector<std::array<int, 4>> holes;
        bool visible = false;
        bool enabled = true;

        friend bool operator==(const Placed&, const Placed&) = default;
    };

    // A child window of a view, with the output whose window it lies in, the layer of its view and the frame that placed it last.
    struct Child {
        Placed applied;
        Placed next;
        std::uint32_t output = 0;
        std::uint32_t layer = 0;
        std::uint64_t frame = 0;
        bool placed = false;
        bool pending = false;
    };

    [[nodiscard]] static _XDisplay* getDisplay();

    // The windows of one output from the top down, the views that the GUIs drew later over the ones they drew before.
    [[nodiscard]] std::vector<unsigned long> getStacking(std::uint32_t output) const;

    static void applyShape(_XDisplay* display, unsigned long window, const Placed& placed);

    std::map<std::uint64_t, Child> children;
    std::map<std::uint32_t, unsigned long> outputWindows;
    std::map<std::uint32_t, std::vector<unsigned long>> stacked;
    std::uint64_t currentFrame = 1;
};

} // namespace haylen::platform::linux
