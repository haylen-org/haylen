package com.haylen.plugins.platformhandlers;

import dev.haylen.plugin.HaylenHandler;
import dev.haylen.plugin.HaylenReply;

// Answers `platform-handlers.explode` by throwing, which fails the call with the code `exception` instead of crashing the app.
final class ExplodeHandler implements HaylenHandler {
    @Override
    public void handle(Object params, HaylenReply reply) {
        throw new IllegalStateException("Java threw on purpose.");
    }
}
