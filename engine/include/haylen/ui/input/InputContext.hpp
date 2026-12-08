#pragma once

namespace haylen::ui {

class Gui;

// What a node reads and asks for while it hears a pointer: the GUI it belongs to, and the release of a pointer that the node holds. A node that wins the gesture arena of a pointer, or that a sliding pointer moved onto, holds the pointer and hears every later event of it wherever it moves until it goes up or is cancelled, unless the node lets it go, which sends the pointer back to the nodes under it.
class InputContext final {
  public:
    explicit InputContext(Gui& owner) noexcept : gui(owner) {}

    InputContext(const InputContext&) = delete;
    InputContext& operator=(const InputContext&) = delete;

    [[nodiscard]] Gui& getGui() const noexcept {
        return gui;
    }

    void releasePointer() noexcept {
        released = true;
    }
    [[nodiscard]] bool isReleased() const noexcept {
        return released;
    }

  private:
    Gui& gui;
    bool released = false;
};

} // namespace haylen::ui
