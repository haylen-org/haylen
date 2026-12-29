package dev.haylen;

import android.view.InputDevice;
import android.view.MotionEvent;
import android.view.PointerIcon;
import android.view.View;

// The pointer of a mouse over the app, which `android::Pointer` of the native side runs: the cursor through `PointerIcon`, the mode `hidden` through the empty icon and the mode `locked` through the pointer capture of the surface. Android holds the capture only while the window has the focus, so the activity captures the pointer again once its window gets the focus back.
final class HaylenPointer {
    // The icons of `Window::Cursor`, in the order of its values, where the default cursor of Android is the arrow.
    private static final int[] ICONS = {PointerIcon.TYPE_ARROW, PointerIcon.TYPE_ARROW, PointerIcon.TYPE_TEXT, PointerIcon.TYPE_CROSSHAIR, PointerIcon.TYPE_HAND, PointerIcon.TYPE_HORIZONTAL_DOUBLE_ARROW, PointerIcon.TYPE_VERTICAL_DOUBLE_ARROW, PointerIcon.TYPE_TOP_LEFT_DIAGONAL_DOUBLE_ARROW, PointerIcon.TYPE_TOP_RIGHT_DIAGONAL_DOUBLE_ARROW, PointerIcon.TYPE_ALL_SCROLL, PointerIcon.TYPE_NO_DROP};
    // The modes of `Window::MouseMode` that Android has, in the order of its values.
    private static final int MODE_NORMAL = 0;
    private static final int MODE_HIDDEN = 1;
    private static final int MODE_LOCKED = 2;

    // What the app asks for, which `HaylenProcess` keeps, so an activity that Android makes again shows the same cursor and captures the pointer too.
    static final class State {
        private volatile int cursor;
        private volatile int mode = MODE_NORMAL;
        private volatile boolean raw;
    }

    private HaylenPointer() {}

    // Called from the frame thread with the value of `Window::Cursor`.
    static void setCursor(int value) {
        state().cursor = value;
        refreshActivity();
    }

    // Called from the frame thread with the value of `Window::MouseMode`, which the native side keeps to the modes that Android has, and whether the locked mouse reports its raw movement, which a captured mouse of Android always reports.
    static void setMode(int value, boolean raw) {
        if (value != MODE_NORMAL && value != MODE_HIDDEN && value != MODE_LOCKED) {
            throw new IllegalArgumentException("Android has no mouse mode " + value + ".");
        }

        State state = state();
        state.mode = value;
        state.raw = raw;
        refreshActivity();
    }

    // Called on the main thread once the surface exists, whenever the app changes the cursor or the mode and whenever the window gets the focus back.
    static void apply(View surface) {
        State state = state();
        int icon = state.mode == MODE_NORMAL ? ICONS[state.cursor] : PointerIcon.TYPE_NULL;
        surface.setPointerIcon(PointerIcon.getSystemIcon(surface.getContext(), icon));

        if (state.mode == MODE_LOCKED && surface.hasWindowFocus()) {
            surface.requestPointerCapture();
        } else if (state.mode != MODE_LOCKED && surface.hasPointerCapture()) {
            surface.releasePointerCapture();
        }
    }

    // Called on the main thread with the events of the captured pointer. A captured mouse stays in the middle of the surface and reports how far it moves in the counts of the device, without the acceleration of the system, with every sample that Android batched into the event, the buttons that it presses and releases and the steps of its wheel. A captured touchpad reports where its fingers lie instead, which the app does not read.
    static boolean receive(View surface, MotionEvent event) {
        if (!event.isFromSource(InputDevice.SOURCE_MOUSE_RELATIVE)) {
            return false;
        }

        float x = surface.getWidth() * 0.5f;
        float y = surface.getHeight() * 0.5f;
        switch (event.getActionMasked()) {
            case MotionEvent.ACTION_MOVE -> {
                float deltaX = event.getX();
                float deltaY = event.getY();
                for (int index = 0; index < event.getHistorySize(); ++index) {
                    deltaX += event.getHistoricalX(index);
                    deltaY += event.getHistoricalY(index);
                }

                nativeMove(x, y, deltaX, deltaY, state().raw);
                return true;
            }
            case MotionEvent.ACTION_BUTTON_PRESS, MotionEvent.ACTION_BUTTON_RELEASE -> {
                int button = toButton(event.getActionButton());
                if (button < 0) {
                    return false;
                }

                nativeButton(button, event.getActionMasked() == MotionEvent.ACTION_BUTTON_PRESS, x, y);
                return true;
            }
            case MotionEvent.ACTION_SCROLL -> {
                nativeScroll(x, y, -event.getAxisValue(MotionEvent.AXIS_HSCROLL), event.getAxisValue(MotionEvent.AXIS_VSCROLL));
                return true;
            }
            default -> {
                return false;
            }
        }
    }

    // The buttons of `input::MouseButton`, in the order of its values, or -1 for a button that the app does not read.
    private static int toButton(int button) {
        return switch (button) {
            case MotionEvent.BUTTON_PRIMARY -> 0;
            case MotionEvent.BUTTON_SECONDARY -> 1;
            case MotionEvent.BUTTON_TERTIARY -> 2;
            case MotionEvent.BUTTON_BACK -> 3;
            case MotionEvent.BUTTON_FORWARD -> 4;
            default -> -1;
        };
    }

    private static void refreshActivity() {
        HaylenActivity activity = HaylenBridge.activity();
        if (activity != null) {
            activity.runOnUiThread(activity::applyPointer);
        }
    }

    private static State state() {
        return HaylenProcess.get().pointer();
    }

    private static native void nativeMove(float x, float y, float deltaX, float deltaY, boolean raw);

    private static native void nativeButton(int button, boolean pressed, float x, float y);

    private static native void nativeScroll(float x, float y, float stepsX, float stepsY);
}
