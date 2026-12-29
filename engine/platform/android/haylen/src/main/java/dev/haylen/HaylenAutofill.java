package dev.haylen;

import android.content.Context;
import android.graphics.Rect;
import android.text.InputType;
import android.util.SparseArray;
import android.view.View;
import android.view.ViewStructure;
import android.view.autofill.AutofillManager;
import android.view.autofill.AutofillValue;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;
import org.json.JSONArray;
import org.json.JSONObject;

// The text fields of the engine as the autofill service of the system sees them: one view over the surface of the app whose virtual children are the fields on the screen that hold a value the service fills and keeps, such as an account and its password. The service fills every field of a form at once, and each value goes back to the engine whole, also for a field that does not edit. The hidden editors stay out of autofill, so the service hears each field once, through this view.
final class HaylenAutofill extends View {
    // The hints follow the order of `TextInput::ContentType` in `haylen/platform/TextInput.hpp`, and a content type without a hint of Android, such as an address of the web, tells the service nothing.
    private static final String[] HINTS = {
        null,
        View.AUTOFILL_HINT_USERNAME,
        View.AUTOFILL_HINT_PASSWORD,
        "newPassword",
        "smsOTPCode",
        View.AUTOFILL_HINT_EMAIL_ADDRESS,
        View.AUTOFILL_HINT_PHONE,
        "personName",
        "personGivenName",
        "personFamilyName",
        "streetAddress",
        View.AUTOFILL_HINT_POSTAL_CODE,
        "addressLocality",
        "addressCountry",
        View.AUTOFILL_HINT_CREDIT_CARD_NUMBER,
        View.AUTOFILL_HINT_CREDIT_CARD_EXPIRATION_DATE,
        View.AUTOFILL_HINT_CREDIT_CARD_SECURITY_CODE,
        null,
    };
    private static final int CONTENT_PASSWORD = 2;
    private static final int CONTENT_NEW_PASSWORD = 3;
    private static final int CONTENT_CREDIT_CARD_SECURITY_CODE = 16;

    // A field on the screen, with its place in pixels of the window and its current text.
    private static final class Field {
        final long id;
        final int virtualId;
        final int contentType;
        final Rect bounds;
        String text;

        Field(long id, int virtualId, int contentType, Rect bounds, String text) {
            this.id = id;
            this.virtualId = virtualId;
            this.contentType = contentType;
            this.bounds = bounds;
            this.text = text;
        }
    }

    private final AutofillManager manager;
    private final Map<Long, Integer> virtualIds = new HashMap<>();
    private final List<Field> fields = new ArrayList<>();
    private Field editing;

    HaylenAutofill(Context context, AutofillManager manager) {
        super(context);
        this.manager = manager;
        setImportantForAutofill(IMPORTANT_FOR_AUTOFILL_YES);
        setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
        setFocusable(false);
        // Android counts every view that may draw as painted, and this one covers the whole surface, so without the flag the system would blend the empty window of the activity over the app in every frame.
        setWillNotDraw(true);
    }

    // Takes the fields on the screen, of which only those that hold a value of the service reach it, and keeps the field that edits while it scrolls out of sight. The service hears which fields come and go, so it knows when a form left the screen.
    void setFields(JSONArray list) {
        List<Field> previous = new ArrayList<>(fields);
        fields.clear();
        for (int index = 0; index < list.length(); ++index) {
            JSONObject value = list.optJSONObject(index);
            if (value != null && fills(value)) {
                fields.add(toField(value));
            }
        }

        if (editing != null && find(fields, editing.id) == null) {
            fields.add(editing);
        }

        for (Field gone : previous) {
            if (find(fields, gone.id) == null) {
                manager.notifyViewVisibilityChanged(this, gone.virtualId, false);
            }
        }

        for (Field shown : fields) {
            if (find(previous, shown.id) == null) {
                manager.notifyViewVisibilityChanged(this, shown.virtualId, true);
            }
        }
    }

    // Follows the field that edits, whose values the service offers while it edits, and hears the text that the engine gives it.
    void edit(JSONObject value) {
        long id = value.optLong("id");
        if (editing != null && editing.id != id) {
            exit();
        }

        if (!fills(value)) {
            return;
        }

        Field field = toField(value);
        // The service reads the fields in their order on the screen, so the field that edits keeps its place among them.
        int place = fields.indexOf(find(fields, id));
        if (place >= 0) {
            fields.set(place, field);
        } else {
            fields.add(field);
        }

        if (editing == null) {
            editing = field;
            manager.notifyViewEntered(this, field.virtualId, toScreen(field.bounds));
            return;
        }

        String previous = editing.text;
        editing = field;
        if (!field.text.equals(previous)) {
            manager.notifyValueChanged(this, field.virtualId, AutofillValue.forText(field.text));
        }
    }

    // Takes what the person typed into the field that edits, so the service keeps it once the form is sent.
    void changed(long id, String text) {
        if (editing == null || editing.id != id || text.equals(editing.text)) {
            return;
        }

        editing.text = text;
        manager.notifyValueChanged(this, editing.virtualId, AutofillValue.forText(text));
    }

    void exit() {
        if (editing == null) {
            return;
        }

        manager.notifyViewExited(this, editing.virtualId);
        editing = null;
    }

    // The person sent a form, so the service may offer to keep what its fields hold.
    void commit() {
        exit();
        manager.commit();
    }

    @Override
    public void onProvideAutofillVirtualStructure(ViewStructure structure, int flags) {
        structure.setClassName(getClass().getName());
        int index = structure.addChildCount(fields.size());
        for (Field field : fields) {
            boolean secret = isSecret(field.contentType);
            ViewStructure child = structure.newChild(index++);
            child.setAutofillId(structure.getAutofillId(), field.virtualId);
            child.setClassName("android.widget.EditText");
            child.setAutofillType(AUTOFILL_TYPE_TEXT);
            child.setAutofillValue(AutofillValue.forText(field.text));
            child.setDataIsSensitive(secret);
            child.setInputType(secret ? InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_VARIATION_PASSWORD : InputType.TYPE_CLASS_TEXT);
            child.setDimens(field.bounds.left, field.bounds.top, 0, 0, field.bounds.width(), field.bounds.height());
            child.setVisibility(VISIBLE);
            child.setFocused(editing != null && editing.id == field.id);

            String hint = HINTS[field.contentType];
            if (hint != null) {
                child.setAutofillHints(new String[] {hint});
            }
        }
    }

    // Each value that the service fills goes to the engine whole, for the field it belongs to.
    @Override
    public void autofill(SparseArray<AutofillValue> values) {
        for (int index = 0; index < values.size(); ++index) {
            Field field = findVirtual(values.keyAt(index));
            AutofillValue value = values.valueAt(index);
            if (field == null || value == null || !value.isText()) {
                continue;
            }

            String text = value.getTextValue().toString();
            field.text = text;
            nativeTextAutofilled(field.id, text.getBytes(StandardCharsets.UTF_8));
        }
    }

    // A field reaches the service when it belongs to a form or holds a value that the service knows.
    private static boolean fills(JSONObject value) {
        return value.optLong("form") != 0 || value.optInt("contentType") != 0;
    }

    private static boolean isSecret(int contentType) {
        return contentType == CONTENT_PASSWORD || contentType == CONTENT_NEW_PASSWORD || contentType == CONTENT_CREDIT_CARD_SECURITY_CODE;
    }

    private Field toField(JSONObject value) {
        long id = value.optLong("id");
        Integer virtualId = virtualIds.get(id);
        if (virtualId == null) {
            virtualId = virtualIds.size() + 1;
            virtualIds.put(id, virtualId);
        }

        int contentType = Math.max(0, Math.min(value.optInt("contentType"), HINTS.length - 1));
        int x = value.optInt("x");
        int y = value.optInt("y");
        return new Field(id, virtualId, contentType, new Rect(x, y, x + value.optInt("width"), y + value.optInt("height")), value.optString("text"));
    }

    private static Field find(List<Field> list, long id) {
        for (Field field : list) {
            if (field.id == id) {
                return field;
            }
        }

        return null;
    }

    private Field findVirtual(int virtualId) {
        for (Field field : fields) {
            if (field.virtualId == virtualId) {
                return field;
            }
        }

        return null;
    }

    private Rect toScreen(Rect bounds) {
        int[] origin = new int[2];
        getLocationOnScreen(origin);
        Rect screen = new Rect(bounds);
        screen.offset(origin[0], origin[1]);
        return screen;
    }

    private static native void nativeTextAutofilled(long field, byte[] text);
}
