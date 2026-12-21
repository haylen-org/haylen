package dev.haylen.plugin;

import org.json.JSONObject;

// Hears an event of the engine on the main thread with the fields of the event as one object. A listener that throws is logged and keeps no other listener from hearing the event.
@FunctionalInterface
public interface HaylenListener {
    void hear(JSONObject fields) throws Exception;
}
