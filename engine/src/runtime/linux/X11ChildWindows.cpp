#include "runtime/linux/X11ChildWindows.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <utility>

#include "runtime/NativeWindow.hpp"

// Xlib defines macros such as `None` and `Bool`, so it comes after the engine headers that use those names.
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/extensions/shape.h>

namespace haylen::platform::linux {

std::uint64_t X11ChildWindows::getParent(std::uint32_t output) const {
    if (output == 0) {
        return reinterpret_cast<std::uintptr_t>(NativeWindow::getHandle());
    }

    const auto found = outputWindows.find(output);
    return found != outputWindows.end() ? found->second : 0;
}

void X11ChildWindows::followOutput(std::uint32_t output, unsigned long window) {
    if (window != 0) {
        outputWindows[output] = window;
    }
}

// The views of the output already went with their nodes, so the window only leaves the order of the stacks.
void X11ChildWindows::closeOutput(std::uint32_t output) {
    outputWindows.erase(output);
    stacked.erase(output);
}

::Display* X11ChildWindows::getDisplay() {
    return static_cast<::Display*>(NativeWindow::getDisplay());
}

// The frame comes in framebuffer pixels, which a window of the app that caps its pixel density holds fewer of than the pixels of the window, while the render target of an output fills its window pixel for pixel. A child takes no rotation or shear, so it lies over the rectangle that the scale and the translation of the transform give its node.
void X11ChildWindows::place(std::uint64_t window, std::uint32_t output, const NativeViewClient::Frame& frame, bool takesPointer) {
    const float scale = output == 0 ? NativeWindow::getScale() : 1.0F;
    const float left = (frame.rect.x * frame.linear.x + frame.translation.x) / scale;
    const float top = (frame.rect.y * frame.linear.w + frame.translation.y) / scale;
    const float width = frame.rect.width * std::abs(frame.linear.x) / scale;
    const float height = frame.rect.height * std::abs(frame.linear.w) / scale;

    Child& child = children[window];
    Placed& next = child.next;
    next.bounds = {static_cast<int>(std::lround(left)), static_cast<int>(std::lround(top)), static_cast<int>(std::lround(width)), static_cast<int>(std::lround(height))};
    next.clip = {static_cast<int>(std::lround(frame.clip.x / scale)) - next.bounds[0], static_cast<int>(std::lround(frame.clip.y / scale)) - next.bounds[1], static_cast<int>(std::lround(frame.clip.width / scale)), static_cast<int>(std::lround(frame.clip.height / scale))};
    next.radii = {static_cast<int>(std::lround(frame.radii.x / scale)), static_cast<int>(std::lround(frame.radii.y / scale)), static_cast<int>(std::lround(frame.radii.z / scale)), static_cast<int>(std::lround(frame.radii.w / scale))};
    next.holes.resize(frame.touchRegions.size());
    for (std::size_t index = 0; index < frame.touchRegions.size(); ++index) {
        const HaylenRect& region = frame.touchRegions[index];
        next.holes[index] = {static_cast<int>(std::lround(region.x / scale)) - next.bounds[0], static_cast<int>(std::lround(region.y / scale)) - next.bounds[1], static_cast<int>(std::lround(region.width / scale)), static_cast<int>(std::lround(region.height / scale))};
    }

    next.visible = frame.visible && frame.opacity > 0.0F && next.bounds[2] > 0 && next.bounds[3] > 0;
    next.enabled = takesPointer;
    child.output = output;
    child.layer = frame.layer;
    child.frame = currentFrame;
    child.pending = !child.placed || next != child.applied;
}

void X11ChildWindows::forget(std::uint64_t window) {
    children.erase(window);
}

void X11ChildWindows::blur(std::uint32_t output) const {
    const std::uint64_t parent = getParent(output);
    if (parent == 0) {
        return;
    }

    ::Display* display = getDisplay();
    XSetInputFocus(display, static_cast<::Window>(parent), RevertToParent, CurrentTime);
    XFlush(display);
}

// The order of the stack of each window applies first, so a child that shows in this frame never shows over a view that the GUIs drew after it, and then the bounds, the shapes and the mapping of the windows that changed. X11 restacks only the children of one parent together.
void X11ChildWindows::commit() {
    ++currentFrame;
    if (children.empty()) {
        return;
    }

    ::Display* display = getDisplay();
    std::vector<std::uint32_t> outputs;
    for (const auto& entry : children) {
        if (std::ranges::find(outputs, entry.second.output) == outputs.end()) {
            outputs.push_back(entry.second.output);
        }
    }

    bool changed = false;
    for (const std::uint32_t output : outputs) {
        std::vector<::Window> stacking = getStacking(output);
        std::vector<::Window>& applied = stacked[output];
        if (stacking != applied) {
            XRestackWindows(display, stacking.data(), static_cast<int>(stacking.size()));
            applied = std::move(stacking);
            changed = true;
        }
    }

    for (auto& [window, child] : children) {
        if (!child.pending) {
            continue;
        }

        changed = true;
        const auto handle = static_cast<::Window>(window);
        const Placed& next = child.next;
        if (next.visible) {
            XMoveResizeWindow(display, handle, next.bounds[0], next.bounds[1], static_cast<unsigned int>(next.bounds[2]), static_cast<unsigned int>(next.bounds[3]));
            applyShape(display, handle, next);
            XMapWindow(display, handle);
        } else {
            XUnmapWindow(display, handle);
        }

        child.applied = next;
        child.placed = true;
        child.pending = false;
    }

    if (changed) {
        XFlush(display);
    }
}

std::vector<::Window> X11ChildWindows::getStacking(std::uint32_t output) const {
    std::vector<::Window> stacking;
    for (const auto& entry : children) {
        if (entry.second.output == output) {
            stacking.push_back(static_cast<::Window>(entry.first));
        }
    }

    // clang-format off
    std::ranges::stable_sort(stacking, [this](::Window first, ::Window second) {
        return children.at(first).layer > children.at(second).layer;
    });
    // clang-format on
    return stacking;
}

// The shape of a window is its clip, with each rounded corner cut along its quarter of a circle and the regions of the GUI taken out, and a window that takes no pointer has an empty input shape.
void X11ChildWindows::applyShape(::Display* display, ::Window window, const Placed& placed) {
    const int width = placed.bounds[2];
    const int height = placed.bounds[3];

    // The corners run from the top left clockwise, each with its center and the angle where its arc starts.
    const std::array<std::array<int, 2>, 4> corners{{{0, 0}, {width, 0}, {width, height}, {0, height}}};
    std::vector<XPoint> outline;
    for (std::size_t index = 0; index < corners.size(); ++index) {
        const int radius = std::min({placed.radii[index], width / 2, height / 2});
        if (radius <= 0) {
            outline.push_back({.x = static_cast<short>(corners[index][0]), .y = static_cast<short>(corners[index][1])});
            continue;
        }

        const double centerX = corners[index][0] == 0 ? radius : width - radius;
        const double centerY = corners[index][1] == 0 ? radius : height - radius;
        const double start = std::numbers::pi * (1.0 + 0.5 * static_cast<double>(index));
        for (int step = 0; step <= radius; ++step) {
            const double angle = start + std::numbers::pi * 0.5 * step / radius;
            outline.push_back({.x = static_cast<short>(std::lround(centerX + radius * std::cos(angle))), .y = static_cast<short>(std::lround(centerY + radius * std::sin(angle)))});
        }
    }

    Region shape = XPolygonRegion(outline.data(), static_cast<int>(outline.size()), WindingRule);
    Region clip = XCreateRegion();
    XRectangle clipRectangle{.x = static_cast<short>(placed.clip[0]), .y = static_cast<short>(placed.clip[1]), .width = static_cast<unsigned short>(std::max(0, placed.clip[2])), .height = static_cast<unsigned short>(std::max(0, placed.clip[3]))};
    XUnionRectWithRegion(&clipRectangle, clip, clip);
    XIntersectRegion(shape, clip, shape);
    XDestroyRegion(clip);
    for (const std::array<int, 4>& hole : placed.holes) {
        Region taken = XCreateRegion();
        XRectangle holeRectangle{.x = static_cast<short>(hole[0]), .y = static_cast<short>(hole[1]), .width = static_cast<unsigned short>(std::max(0, hole[2])), .height = static_cast<unsigned short>(std::max(0, hole[3]))};
        XUnionRectWithRegion(&holeRectangle, taken, taken);
        XSubtractRegion(shape, taken, shape);
        XDestroyRegion(taken);
    }

    XShapeCombineRegion(display, window, ShapeBounding, 0, 0, shape, ShapeSet);
    XDestroyRegion(shape);
    if (placed.enabled) {
        XShapeCombineMask(display, window, ShapeInput, 0, 0, None, ShapeSet);
    } else {
        XShapeCombineRectangles(display, window, ShapeInput, 0, 0, nullptr, 0, ShapeSet, Unsorted);
    }
}

} // namespace haylen::platform::linux
