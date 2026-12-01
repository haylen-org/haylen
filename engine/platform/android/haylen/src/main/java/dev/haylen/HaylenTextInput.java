package dev.haylen;

import android.content.Context;
import android.widget.FrameLayout;
import java.nio.charset.StandardCharsets;
import java.util.function.Consumer;
import org.json.JSONException;
import org.json.JSONObject;

// The text input of the activity, which edits the focused text field of the engine through two hidden editors that take turns. A field that starts editing, or that asks for another keyboard or return key, goes to the editor that the input method does not serve, which takes the field whole before it takes the focus, as the focus moves between the fields of a form. So the input method starts once on each field and never reads a field through a connection that a second start already closed.
final class HaylenTextInput {
    // The text input that edits, which the main thread sets and the frame thread reads.
    private static volatile HaylenTextInput current;

    private final HaylenEditText[] editors;
    private HaylenEditText active;
    private boolean keyboardShown;

    HaylenTextInput(Context context, FrameLayout content) {
        editors = new HaylenEditText[] {new HaylenEditText(context), new HaylenEditText(context)};
        for (HaylenEditText editor : editors) {
            content.addView(editor, new FrameLayout.LayoutParams(1, 1));
        }
    }

    static void attach(HaylenTextInput input) {
        current = input;
    }

    // A newer activity may have attached its own text input before an older one goes away.
    static void detach(HaylenTextInput input) {
        if (current == input) {
            current = null;
        }
    }

    // Called from the frame thread of the engine with the field as JSON, which the UI thread applies.
    static void edit(byte[] json) {
        try {
            JSONObject field = new JSONObject(new String(json, StandardCharsets.UTF_8));
            onUiThread(input -> input.apply(field));
        } catch (JSONException error) {
            throw new IllegalArgumentException("The engine sent a text field that is not JSON.", error);
        }
    }

    static void finish() {
        onUiThread(HaylenTextInput::stop);
    }

    // Lets the field being edited go, as the back button does, and returns whether a field was being edited.
    boolean dismiss() {
        return active != null && active.dismiss();
    }

    // A keyboard that hides while a field edits, by its own button or for a change of the configuration such as a turn of the device, leaves the field editing, as it leaves a native field focused, and a change of the field shows it again.
    void setKeyboardShown(boolean shown) {
        keyboardShown = shown;
    }

    private static void onUiThread(Consumer<HaylenTextInput> action) {
        HaylenActivity activity = HaylenBridge.activity();
        HaylenTextInput input = current;
        if (activity != null && input != null) {
            activity.runOnUiThread(() -> action.accept(input));
        }
    }

    // The editor that edits lets the field go only once the next editor took the focus from it, so the focus never leaves the editors in between.
    private void apply(JSONObject field) {
        if (active != null && active.edits(field)) {
            active.update(field, keyboardShown);
            return;
        }

        HaylenEditText next = active == editors[0] ? editors[1] : editors[0];
        next.start(field);

        if (active != null) {
            active.release();
        }

        active = next;
    }

    private void stop() {
        if (active == null) {
            return;
        }

        active.stop();
        active = null;
    }
}
