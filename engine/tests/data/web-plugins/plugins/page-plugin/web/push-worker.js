// The script that the plugin of the plugin check adds to the service worker of the site, which hands the text of every push message to the pages of the site.
class PushWorker {
    static install(scope) {
        scope.addEventListener("push", (event) => event.waitUntil(PushWorker.forward(scope, event.data.text())));
    }

    // The page that registered the worker loaded without it, so no worker controls that page yet.
    static async forward(scope, text) {
        for (const client of await scope.clients.matchAll({ includeUncontrolled: true })) {
            client.postMessage({ push: text });
        }
    }
}

PushWorker.install(self);
