package dev.haylen;

import android.content.Context;
import android.graphics.Rect;
import android.view.autofill.AutofillManager;
import android.widget.FrameLayout;
import java.nio.charset.StandardCharsets;
import java.util.function.Consumer;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

// The text input of the activity, which edits the focused text field of the engine through two hidden editors that take turns. A field that starts editing, or that asks for another keyboard or return key, goes to the editor that the input method does not serve, which takes the field whole before it takes the focus, as the focus moves between the fields of a form. So the input method starts once on each field and never reads a field through a connection that a second start already closed. The autofill service of the system sees the fields on the screen through `HaylenAutofill`, on a device that has one, and the floating edit menu of the system shows over a field through `HaylenEditMenu`.
final class HaylenTextInput {
    // The text input of the process, which `HaylenProcess` keeps: the text input that edits, which the main thread sets and the frame thread reads.
    static final class State {
        private volatile HaylenTextInput current;
    }

    private final HaylenEditText[] editors;
    private final HaylenAutofill autofill;
    private final HaylenEditMenu editMenu;
    // Hands a press of the back button to the app.
    private final Runnable back;
    private HaylenEditText active;
    private boolean keyboardShown;
    // Whether the app hears a press of the back button once the engine let the field go.
    private boolean handsBack;

    HaylenTextInput(Context context, FrameLayout content, Runnable back) {
        this.back = back;
        AutofillManager manager = context.getSystemService(AutofillManager.class);
        autofill = manager != null ? new HaylenAutofill(context, manager) : null;
        if (autofill != null) {
            content.addView(autofill, new FrameLayout.LayoutParams(FrameLayout.LayoutParams.MATCH_PARENT, FrameLayout.LayoutParams.MATCH_PARENT));
        }

        editors = new HaylenEditText[] {new HaylenEditText(context, this::typed), new HaylenEditText(context, this::typed)};
        for (HaylenEditText editor : editors) {
            content.addView(editor, new FrameLayout.LayoutParams(1, 1));
        }

        editMenu = new HaylenEditMenu(content, this::editorOf);
    }

    static void attach(HaylenTextInput input) {
        state().current = input;
    }

    // A newer activity may have attached its own text input before an older one goes away.
    static void detach(HaylenTextInput input) {
        State state = state();
        if (state.current == input) {
            state.current = null;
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

    // Called from the frame thread of the engine with the fields on the screen as a JSON list.
    static void setVisibleFields(byte[] json) {
        try {
            JSONArray fields = new JSONArray(new String(json, StandardCharsets.UTF_8));
            onUiThread(input -> input.setFields(fields));
        } catch (JSONException error) {
            throw new IllegalArgumentException("The engine sent text fields that are not JSON.", error);
        }
    }

    static void submitForm() {
        onUiThread(HaylenTextInput::commit);
    }

    // Called from the frame thread of the engine with the field, the target in pixels of the window and the commands as the numbers of `TextInput::EditCommand`, as JSON.
    static void showEditMenu(byte[] json) {
        try {
            JSONObject menu = new JSONObject(new String(json, StandardCharsets.UTF_8));
            int x = menu.getInt("x");
            int y = menu.getInt("y");
            Rect target = new Rect(x, y, x + menu.getInt("width"), y + menu.getInt("height"));
            JSONArray list = menu.getJSONArray("commands");
            int[] commands = new int[list.length()];
            for (int index = 0; index < commands.length; ++index) {
                commands[index] = list.getInt(index);
            }

            long field = menu.getLong("field");
            onUiThread(input -> input.editMenu.show(field, target, commands));
        } catch (JSONException error) {
            throw new IllegalArgumentException("The engine sent an edit menu that is not JSON.", error);
        }
    }

    static void hideEditMenu() {
        onUiThread(input -> input.editMenu.hide());
    }

    // Whether a field of the app edits, which back lets go of before it reaches the app.
    boolean isEditing() {
        return active != null;
    }

    // Lets the field being edited go, as the back button does, and returns whether a field was being edited. Over a keyboard that already hid, that changes nothing a person sees, so the app hears the press once the engine let the field go, as the screen of a native field hears it. The field hears it no more by then, so it keeps its text, which the escape key of a keyboard would take back.
    boolean dismiss() {
        boolean dismissed = active != null && active.dismiss();
        handsBack = dismissed && !keyboardShown;
        return dismissed;
    }

    // A keyboard that hides while a field edits, by its own button or for a change of the configuration such as a turn of the device, leaves the field editing, as it leaves a native field focused, and a change of the field shows it again.
    void setKeyboardShown(boolean shown) {
        keyboardShown = shown;
    }

    private static State state() {
        return HaylenProcess.get().textInput();
    }

    private static void onUiThread(Consumer<HaylenTextInput> action) {
        HaylenActivity activity = HaylenBridge.activity();
        HaylenTextInput input = state().current;
        if (activity != null && input != null) {
            activity.runOnUiThread(() -> action.accept(input));
        }
    }

    // The editor that edits lets the field go only once the next editor took the focus from it, so the focus never leaves the editors in between.
    private void apply(JSONObject field) {
        if (autofill != null) {
            autofill.edit(field);
        }

        if (active != null && active.edits(field)) {
            active.update(field, keyboardShown);
            return;
        }

        // The menu of a field belongs to its editing, so it closes once another field edits.
        if (active == null || !active.editsField(field.optLong("id"))) {
            editMenu.hide();
        }

        handsBack = false;
        HaylenEditText next = active == editors[0] ? editors[1] : editors[0];
        next.start(field);

        if (active != null) {
            active.release();
        }

        active = next;
    }

    private void stop() {
        if (autofill != null) {
            autofill.exit();
        }

        editMenu.hide();

        if (active == null) {
            return;
        }

        active.stop();
        active = null;

        if (handsBack) {
            handsBack = false;
            back.run();
        }
    }

    private void setFields(JSONArray fields) {
        if (autofill != null) {
            autofill.setFields(fields);
        }
    }

    private void commit() {
        if (autofill != null) {
            autofill.commit();
        }
    }

    // The engine shows the edit menu only for the field that edits, and the menu closes once that field stops editing, so a field of the menu always has its editor.
    private HaylenEditText editorOf(long field) {
        return active != null && active.editsField(field) ? active : null;
    }

    private void typed(long field, String text) {
        if (autofill != null) {
            autofill.changed(field, text);
        }
    }
}
