#pragma once

namespace haylen::ui {

// What a node wants from a pointer that goes down on it or on a node inside it, which the gesture arena of the pointer weighs against what the nodes around it want.
struct GestureInterest {
    // The press of a control, which a release turns into a tap.
    bool tap = false;

    // A long press, such as one that opens a context menu.
    bool longPress = false;

    // A source of drag and drop, which the mouse or a pen drags past the slop and a finger drags after a long press.
    bool dragSource = false;

    // A control that follows the pointer while it is held, such as a touch stick, which claims the pointer at once.
    bool claim = false;

    // A control that takes a pressed pointer that slides onto it and lets it go when it slides off, such as a touch button that a thumb rolls onto.
    bool slideIn = false;

    // An area whose content a finger drags along the axes it can scroll along now, and whether its content glides by itself, so a finger that lands on it catches the content.
    bool scrollsHorizontally = false;
    bool scrollsVertically = false;
    bool gliding = false;

    [[nodiscard]] bool isEmpty() const noexcept {
        return !tap && !longPress && !dragSource && !claim && !slideIn && !scrollsHorizontally && !scrollsVertically;
    }
};

} // namespace haylen::ui
