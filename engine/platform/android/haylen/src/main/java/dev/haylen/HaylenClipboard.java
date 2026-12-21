package dev.haylen;

import android.content.ClipData;
import android.content.ClipboardManager;
import java.nio.charset.StandardCharsets;
import java.util.HashMap;
import java.util.Map;
import org.json.JSONObject;

// The clipboard of the system, which `android::Clipboard` of the native side reads and writes through the activity that shows the app.
final class HaylenClipboard {
    private HaylenClipboard() {}

    // Called from the frame thread of the engine, which puts text on the clipboard of the system and hears the JSON of the answer, unsupported while no activity exists.
    static byte[] set(byte[] text) {
        HaylenActivity activity = HaylenBridge.activity();
        if (activity == null) {
            return answer("unsupported", "The clipboard is out of reach while the app has no activity.");
        }

        activity.getSystemService(ClipboardManager.class).setPrimaryClip(ClipData.newPlainText("text", new String(text, StandardCharsets.UTF_8)));
        return answer("granted", "");
    }

    // Called from the frame thread of the engine, which reads the text on the clipboard of the system, empty when it holds none or Android keeps it from an app without the focus.
    static byte[] text() {
        HaylenActivity activity = HaylenBridge.activity();
        ClipData clip = activity != null ? activity.getSystemService(ClipboardManager.class).getPrimaryClip() : null;
        CharSequence text = clip != null && clip.getItemCount() > 0 ? clip.getItemAt(0).coerceToText(activity) : "";
        return text.toString().getBytes(StandardCharsets.UTF_8);
    }

    // The JSON of `SystemAnswer::fromJson`.
    private static byte[] answer(String state, String message) {
        Map<String, Object> answer = new HashMap<>();
        answer.put("state", state);
        answer.put("message", message);
        return new JSONObject(answer).toString().getBytes(StandardCharsets.UTF_8);
    }
}
