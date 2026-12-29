#pragma once

namespace haylen::ui {

// What a node wants from a pointer that goes down on it or on a node inside it, which the gesture arena of the pointer weighs against what the nodes around it want.
struct GestureInterest {
    // The press of a control, which a release turns into a tap.
    bool tap = false;

    // A long press, such as one that opens a context menu.
    bool longPress = false;

    // A source of drag and drop, which the mouse or a precise pen drags past the slop and a finger, or a pen that scrolls as one, drags after a long press.
    bool dragSource = false;

    // Whether the mouse and a precise pen that rest on the source of drag and drop take it for a long press, as a finger does, so a node that is a source and hears long presses gets both.
    bool dragRests = false;

    // A control that follows the pointer while it is held, such as a touch stick, which claims the pointer at once.
    bool claim = false;

    // A control that takes a pressed pointer that slides onto it and lets it go when it slides off, such as a touch button that a thumb rolls onto.
    bool slideIn = false;

    // An area whose content a finger drags along the axes it can scroll along now, and whether its content glides by itself, so a finger that lands on it catches the content.
    bool scrollsHorizontally = false;
    bool scrollsVertically = false;
    bool gliding = false;

    // A surface that any pointer, the mouse included, moves along an axis once it travels past the slop, such as a sheet that a drag moves between its detents or a message that a swipe sends away.
    bool pansHorizontally = false;
    bool pansVertically = false;

    // The way that a pan along an axis goes, 1 toward the right or the bottom and -1 toward the left or the top, or 0 for both, such as a screen that a finger drags in from an edge.
    int panSide = 0;

    // A view that two fingers scale and move together, such as an image view or a map. A second finger that lands on it while the first finger holds a press on it makes a pinch of the two, so the node also wants a tap, which holds the press of the first finger.
    bool pinches = false;

    // A swipe in any direction along which no area around the node scrolls and no surface pans, such as a row that a swipe throws away or a page that it turns.
    bool swipes = false;

    // Whether a pen that touches the screen scrolls the area as a finger does. An area that turns it off, such as one that holds a canvas to draw on, makes a pen that goes down inside it a precise pointer for every node under it, which presses at once and drags a source of drag and drop past the slop.
    bool penScrolls = true;

    // A press that stays the app's, which the node hears only to take the focus, such as a press on a play area.
    bool appPress = false;

    [[nodiscard]] bool isEmpty() const noexcept {
        return !tap && !longPress && !dragSource && !claim && !slideIn && !scrollsHorizontally && !scrollsVertically && !pansHorizontally && !pansVertically && !pinches && !swipes;
    }
};

} // namespace haylen::ui
