package dev.haylen;

import android.content.Context;
import android.text.Editable;
import android.text.InputFilter;
import android.text.InputType;
import android.text.TextWatcher;
import android.text.method.KeyListener;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.inputmethod.BaseInputConnection;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.InputMethodManager;
import android.widget.EditText;
import android.widget.FrameLayout;
import java.nio.charset.StandardCharsets;
import java.util.Arrays;
import java.util.List;
import java.util.function.BiConsumer;
import org.json.JSONObject;

// One of the two hidden fields that edit the focused text field of the engine, which `HaylenTextInput` hands them. The activity adds it over the surface of the app, the engine places it over the field it edits, and the software keyboard, every input method and hardware keyboards type into it while it has the focus. After each change its text, selection and composing span go back to the engine, whose UI keeps the one history of the field, so the editor sends it each undo and redo. Touches pass through it to the app, which places the caret itself, the sticks of controllers reach the app wherever the focus is, and the keys it leaves alone go on to the app.
final class HaylenEditText extends EditText {
    // The actions, keyboards, return keys and capitalizations follow the order of their enums in `haylen/platform/TextInput.hpp`.
    private static final int ACTION_SUBMIT = 0;
    private static final int ACTION_NEXT = 1;
    private static final int ACTION_CANCEL = 2;
    private static final int ACTION_DISMISSED = 3;
    private static final int ACTION_PREVIOUS_CHOICE = 4;
    private static final int ACTION_NEXT_CHOICE = 5;
    private static final int ACTION_CHOOSE = 6;
    private static final int ACTION_MOVE_ROW_UP = 7;
    private static final int ACTION_MOVE_ROW_DOWN = 8;
    private static final int ACTION_MOVE_ROW_LEFT = 9;
    private static final int ACTION_MOVE_ROW_RIGHT = 10;
    private static final int ACTION_MOVE_ROW_START = 11;
    private static final int ACTION_MOVE_ROW_END = 12;
    private static final int ACTION_MOVE_PAGE_UP = 13;
    private static final int ACTION_MOVE_PAGE_DOWN = 14;
    private static final int ACTION_PREVIOUS = 23;
    private static final int ACTION_UNDO = 24;
    private static final int ACTION_REDO = 25;

    // The actions that extend the selection follow the ones that move the caret, in the same order.
    private static final int EXTENDING_ACTIONS = 8;

    private static final int KEYBOARD_MULTILINE = 1;
    private static final int KEYBOARD_NUMBER = 2;
    private static final int KEYBOARD_DECIMAL = 3;
    private static final int KEYBOARD_PHONE = 4;
    private static final int KEYBOARD_EMAIL = 5;
    private static final int KEYBOARD_URL = 6;
    private static final int KEYBOARD_PASSWORD = 8;
    private static final int[] RETURN_KEYS = {EditorInfo.IME_ACTION_UNSPECIFIED, EditorInfo.IME_ACTION_DONE, EditorInfo.IME_ACTION_GO, EditorInfo.IME_ACTION_NEXT, EditorInfo.IME_ACTION_SEARCH, EditorInfo.IME_ACTION_SEND};
    private static final int[] CAPITALIZATIONS = {0, InputType.TYPE_TEXT_FLAG_CAP_SENTENCES, InputType.TYPE_TEXT_FLAG_CAP_WORDS, InputType.TYPE_TEXT_FLAG_CAP_CHARACTERS};

    private final InputMethodManager methods;
    private final BiConsumer<Long, String> typed;
    private long field;
    private long revision;
    private boolean multiline;
    private boolean choosing;
    private boolean rowMoves;
    private boolean editing;
    private boolean applying;
    private boolean reportPending;

    // The editor tells the text that the person typed to the listener as well, which the autofill service hears through `HaylenAutofill` and not through the editor, so it sees each field once.
    HaylenEditText(Context context, BiConsumer<Long, String> typed) {
        super(context, null, 0, R.style.Widget_Haylen_EditText);
        methods = context.getSystemService(InputMethodManager.class);
        this.typed = typed;
        setImportantForAutofill(IMPORTANT_FOR_AUTOFILL_NO);
        setAlpha(0.0f);
        setBackground(null);
        setPadding(0, 0, 0, 0);
        setFocusable(false);
        // An editor counts as painted over the app only while it edits, since `Editor` hands the input method its changes as it draws.
        setWillNotDraw(true);
        addTextChangedListener(new TextWatcher() {
            @Override
            public void beforeTextChanged(CharSequence text, int start, int count, int after) {}

            @Override
            public void onTextChanged(CharSequence text, int start, int before, int count) {}

            @Override
            public void afterTextChanged(Editable text) {
                scheduleReport();
            }
        });
        // The return key of a physical keyboard reaches the listener with its event, and breaks the line of a field of several lines instead of ending its editing.
        setOnEditorActionListener((view, action, event) -> {
            if (multiline && event != null) {
                return false;
            }

            if (editing) {
                nativeTextAction(field, ACTION_SUBMIT);
            }

            return true;
        });
        setOnKeyListener((view, code, event) -> onEditKey(code, event));
    }

    // Whether this editor edits the field with the keyboard and the return key that the field asks for, so a change of the field reaches the input method through it.
    boolean edits(JSONObject value) {
        return editing && value.optLong("id") == field && getInputType() == inputType(value) && getImeOptions() == imeOptions(value);
    }

    boolean editsField(long id) {
        return editing && field == id;
    }

    // Takes a field that starts editing while the input method serves another view, which ignores every change of this one. So the keyboard, the return key, the text and the selection are all in place when the editor takes the focus, and the input method starts once, on the field as it is.
    void start(JSONObject value) {
        field = value.optLong("id");
        revision = value.optLong("revision");
        multiline = value.optInt("keyboard") == KEYBOARD_MULTILINE;
        choosing = value.optBoolean("choosing");
        rowMoves = value.optBoolean("rowMoves");
        int type = inputType(value);
        if (getInputType() != type) {
            setInputType(type);
        }

        setImeOptions(imeOptions(value));
        place(value);
        setContent(value);
        limit(value);
        editing = true;
        setWillNotDraw(false);
        setFocusable(true);
        setFocusableInTouchMode(true);
        requestFocus();
        methods.showSoftInput(this, 0);
    }

    // Takes a change of the field that edits, once what the person typed before it reached the engine. A text that the engine replaced restarts the input once, as a native field does when its text is set, while a caret that moved reaches the input method as a move of the selection. The keyboard opens again when the user changes a field whose keyboard hid, such as with a tap that moves the caret, so a field that only moves never brings the keyboard back.
    void update(JSONObject value, boolean keyboardShown) {
        flushReport();
        place(value);
        limit(value);
        choosing = value.optBoolean("choosing");
        rowMoves = value.optBoolean("rowMoves");

        if (!hasFocus()) {
            requestFocus();
        }

        long nextRevision = value.optLong("revision");
        if (nextRevision == revision) {
            return;
        }

        revision = nextRevision;
        if (setContent(value)) {
            methods.restartInput(this);
        }

        if (!keyboardShown) {
            methods.showSoftInput(this, 0);
        }
    }

    // Lets the field go once another editor took the focus from this one.
    void release() {
        editing = false;
        setFocusable(false);
        setWillNotDraw(true);
    }

    // Lets the field go and closes the keyboard, once no field edits.
    void stop() {
        editing = false;
        methods.hideSoftInputFromWindow(getWindowToken(), 0);
        setFocusable(false);
        setWillNotDraw(true);
    }

    // Lets the field being edited go, as the back button does, and returns whether a field was being edited.
    boolean dismiss() {
        if (!editing) {
            return false;
        }

        nativeTextAction(field, ACTION_DISMISSED);
        return true;
    }

    @Override
    public boolean dispatchTouchEvent(MotionEvent event) {
        return false;
    }

    @Override
    protected void onSelectionChanged(int start, int end) {
        super.onSelectionChanged(start, end);
        scheduleReport();
    }

    private void place(JSONObject value) {
        FrameLayout.LayoutParams place = new FrameLayout.LayoutParams(Math.max(1, value.optInt("width")), Math.max(1, value.optInt("height")));
        place.leftMargin = value.optInt("x");
        place.topMargin = value.optInt("y");
        setLayoutParams(place);
    }

    // Puts the text and the selection of the engine in place of the ones of the editor and returns whether the text changed. The editor changes its own text, which leaves the input method connected, while setting a new text would restart the input once more.
    private boolean setContent(JSONObject value) {
        String text = value.optString("text");
        Editable editable = getText();
        boolean replaced = !text.contentEquals(editable);
        applying = true;
        if (replaced) {
            replaceContent(editable, text);
        }

        // The selection runs from where the person started it, so the keys that extend it go on from its other end.
        int start = toUtf16(text, value.optInt("selectionStart"));
        int end = toUtf16(text, value.optInt("selectionEnd"));
        boolean backward = value.optBoolean("selectionBackward");
        setSelection(backward ? end : start, backward ? start : end);
        applying = false;
        return replaced;
    }

    // The text of the engine goes in whole, such as a negative number in a field with the keyboard of whole numbers, since the characters of the keyboard and the limit of the field hold only what the person types. The other filters are those of the system.
    private void replaceContent(Editable editable, String text) {
        InputFilter[] filters = editable.getFilters();
        List<InputFilter> limits = Arrays.asList(getFilters());
        editable.setFilters(Arrays.stream(filters).filter(filter -> !(filter instanceof KeyListener) && !limits.contains(filter)).toArray(InputFilter[]::new));
        editable.replace(0, editable.length(), text);
        editable.setFilters(filters);
    }

    // The limit holds what the user types, while the text the engine sets always fits it already.
    private void limit(JSONObject value) {
        int maxLength = value.optInt("maxLength");
        setFilters(maxLength > 0 ? new InputFilter[] {limitCodePoints(maxLength)} : new InputFilter[0]);
    }

    // The editing state goes to the engine once the input method finished its batch of changes, so text, selection and composing span always match.
    private void scheduleReport() {
        if (!editing || applying || reportPending) {
            return;
        }

        reportPending = true;
        post(this::flushReport);
    }

    // The keys and the changes of the engine come after what the person typed before them.
    private void flushReport() {
        if (reportPending) {
            report();
        }
    }

    private void report() {
        reportPending = false;

        if (!editing) {
            return;
        }

        Editable editable = getText();
        String text = editable.toString();
        int start = BaseInputConnection.getComposingSpanStart(editable);
        int end = BaseInputConnection.getComposingSpanEnd(editable);
        boolean composing = start >= 0 && end > start;
        nativeTextEdited(field, revision, text.getBytes(StandardCharsets.UTF_8), toCodePoints(text, Math.min(getSelectionStart(), getSelectionEnd())), toCodePoints(text, Math.max(getSelectionStart(), getSelectionEnd())), composing ? toCodePoints(text, start) : -1, composing ? toCodePoints(text, end) : -1);
        typed.accept(field, text);
    }

    // Hardware keyboards press tab to move on, tab with Shift to move back, escape to cancel and return to submit a single line, while the UI shows a list of choices at the caret, whose arrows move in it and whose return and tab keys accept the chosen one.
    private boolean onEditKey(int code, KeyEvent event) {
        int action = -1;
        boolean backTab = code == KeyEvent.KEYCODE_TAB && event.isShiftPressed();
        boolean accepts = code == KeyEvent.KEYCODE_TAB || code == KeyEvent.KEYCODE_ENTER || code == KeyEvent.KEYCODE_NUMPAD_ENTER;
        if (backTab) {
            action = ACTION_PREVIOUS;
        } else if (choosing && code == KeyEvent.KEYCODE_DPAD_UP) {
            action = ACTION_PREVIOUS_CHOICE;
        } else if (choosing && code == KeyEvent.KEYCODE_DPAD_DOWN) {
            action = ACTION_NEXT_CHOICE;
        } else if (choosing && accepts) {
            action = ACTION_CHOOSE;
        } else if (code == KeyEvent.KEYCODE_TAB) {
            action = ACTION_NEXT;
        } else if (code == KeyEvent.KEYCODE_ESCAPE) {
            action = ACTION_CANCEL;
        } else if ((code == KeyEvent.KEYCODE_ENTER || code == KeyEvent.KEYCODE_NUMPAD_ENTER) && !multiline) {
            action = ACTION_SUBMIT;
        }

        if (action < 0 && rowMoves && !isComposing()) {
            action = readMove(code, event);
        }

        if (!editing || action < 0) {
            return false;
        }

        if (event.getAction() == KeyEvent.ACTION_DOWN) {
            flushReport();
            nativeTextAction(field, action);
        }

        return true;
    }

    // Undo and redo go to the UI before the input method hears the key, since a keyboard app may keep steps of its own and take back one letter for the keys of a hardware keyboard.
    @Override
    public boolean onKeyPreIme(int code, KeyEvent event) {
        int action = readHistoryStep(code, event);
        if (!editing || action < 0) {
            return super.onKeyPreIme(code, event);
        }

        if (event.getAction() == KeyEvent.ACTION_DOWN) {
            flushReport();
            nativeTextAction(field, action);
        }

        return true;
    }

    // The keyboards on the screen and the menus of the system undo and redo through the commands of the editor.
    @Override
    public boolean onTextContextMenuItem(int id) {
        boolean undo = id == android.R.id.undo;
        if (!undo && id != android.R.id.redo) {
            return super.onTextContextMenuItem(id);
        }

        if (editing) {
            flushReport();
            nativeTextAction(field, undo ? ACTION_UNDO : ACTION_REDO);
        }

        return true;
    }

    // The keys of a hardware keyboard that undo, Control with Z, and redo, Control with Shift and Z or with Y, or -1 for another key.
    private static int readHistoryStep(int code, KeyEvent event) {
        if (code == KeyEvent.KEYCODE_Z && event.hasModifiers(KeyEvent.META_CTRL_ON)) {
            return ACTION_UNDO;
        }

        boolean again = code == KeyEvent.KEYCODE_Z && event.hasModifiers(KeyEvent.META_CTRL_ON | KeyEvent.META_SHIFT_ON);
        return again || (code == KeyEvent.KEYCODE_Y && event.hasModifiers(KeyEvent.META_CTRL_ON)) ? ACTION_REDO : -1;
    }

    private boolean isComposing() {
        int start = BaseInputConnection.getComposingSpanStart(getText());
        return start >= 0 && BaseInputConnection.getComposingSpanEnd(getText()) > start;
    }

    // The keys that move by the rows and the pages of a text on Android, whose Alt with an arrow goes to that end of the row, or -1 for a key that the editor answers itself, such as one that moves by words or to the ends of the text.
    private static int readMove(int code, KeyEvent event) {
        int action = -1;
        boolean plain = event.hasNoModifiers() || event.hasModifiers(KeyEvent.META_SHIFT_ON);
        boolean alternate = event.hasModifiers(KeyEvent.META_ALT_ON) || event.hasModifiers(KeyEvent.META_ALT_ON | KeyEvent.META_SHIFT_ON);
        if (plain && code == KeyEvent.KEYCODE_DPAD_UP) {
            action = ACTION_MOVE_ROW_UP;
        } else if (plain && code == KeyEvent.KEYCODE_DPAD_DOWN) {
            action = ACTION_MOVE_ROW_DOWN;
        } else if (alternate && code == KeyEvent.KEYCODE_DPAD_LEFT) {
            action = ACTION_MOVE_ROW_LEFT;
        } else if (alternate && code == KeyEvent.KEYCODE_DPAD_RIGHT) {
            action = ACTION_MOVE_ROW_RIGHT;
        } else if (plain && code == KeyEvent.KEYCODE_MOVE_HOME) {
            action = ACTION_MOVE_ROW_START;
        } else if (plain && code == KeyEvent.KEYCODE_MOVE_END) {
            action = ACTION_MOVE_ROW_END;
        } else if (plain && code == KeyEvent.KEYCODE_PAGE_UP) {
            action = ACTION_MOVE_PAGE_UP;
        } else if (plain && code == KeyEvent.KEYCODE_PAGE_DOWN) {
            action = ACTION_MOVE_PAGE_DOWN;
        }

        return action >= 0 && event.isShiftPressed() ? action + EXTENDING_ACTIONS : action;
    }

    private static int imeOptions(JSONObject value) {
        boolean multiline = value.optInt("keyboard") == KEYBOARD_MULTILINE;
        return EditorInfo.IME_FLAG_NO_EXTRACT_UI | EditorInfo.IME_FLAG_NO_FULLSCREEN | RETURN_KEYS[value.optInt("returnKey")] | (multiline ? EditorInfo.IME_FLAG_NO_ENTER_ACTION : 0);
    }

    private static int inputType(JSONObject value) {
        int keyboard = value.optInt("keyboard");
        int text = InputType.TYPE_CLASS_TEXT | CAPITALIZATIONS[value.optInt("capitalization")] | (value.optBoolean("autocorrect") ? InputType.TYPE_TEXT_FLAG_AUTO_CORRECT : InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);
        switch (keyboard) {
            case KEYBOARD_MULTILINE:
                return text | InputType.TYPE_TEXT_FLAG_MULTI_LINE;
            case KEYBOARD_NUMBER:
                return InputType.TYPE_CLASS_NUMBER;
            case KEYBOARD_DECIMAL:
                return InputType.TYPE_CLASS_NUMBER | InputType.TYPE_NUMBER_FLAG_DECIMAL;
            case KEYBOARD_PHONE:
                return InputType.TYPE_CLASS_PHONE;
            case KEYBOARD_EMAIL:
                return text | InputType.TYPE_TEXT_VARIATION_EMAIL_ADDRESS;
            case KEYBOARD_URL:
                return text | InputType.TYPE_TEXT_VARIATION_URI;
            case KEYBOARD_PASSWORD:
                return InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_VARIATION_PASSWORD;
            default:
                return text;
        }
    }

    // The engine counts code points, while Java strings count characters outside the Basic Multilingual Plane twice.
    private static int toCodePoints(String text, int index) {
        return text.codePointCount(0, Math.max(0, Math.min(index, text.length())));
    }

    private static int toUtf16(String text, int codePoints) {
        int count = Math.max(0, Math.min(codePoints, text.codePointCount(0, text.length())));
        return text.offsetByCodePoints(0, count);
    }

    private static native void nativeTextEdited(long field, long revision, byte[] text, int selectionStart, int selectionEnd, int compositionStart, int compositionEnd);

    private static native void nativeTextAction(long field, int action);

    // Holds the text to a number of code points, as every platform counts the limit of a field, so an emoji takes one place and not the two of its UTF-16 units.
    private static InputFilter limitCodePoints(int maxLength) {
        return (source, start, end, dest, dstart, dend) -> {
            int kept = Character.codePointCount(dest, 0, dest.length()) - Character.codePointCount(dest, dstart, dend);
            int room = maxLength - kept;
            if (Character.codePointCount(source, start, end) <= room) {
                return null;
            }

            return room <= 0 ? "" : source.subSequence(start, Character.offsetByCodePoints(source, start, room));
        };
    }
}
