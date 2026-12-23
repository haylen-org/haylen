// Web part of the plugin of the plugin check, which answers with what the context of a web module gives a plugin: the features of the permissions policy that the page lacks, the failure of an error of the page, the failure of a result that JSON cannot carry, the text of the web module of the plugin it depends on, the runs of the script of its SDK, the push messages that the service worker of the site forwards, a call that only an input of the person allows, the events that it sends before the app starts and its stop when the runtime ends.
import BasePlugin from "haylen-plugin:base-plugin";

export default class PagePlugin {
    static kEarlyEvents = 40;

    start(context) {
        // The page keeps the newest events of each name until the first app starts, so the app hears 32 of these 40. They reach the engine in one frame as one retained batch, which waits for the first listener however late the scripts of the app start.
        for (let index = 0; index < PagePlugin.kEarlyEvents; ++index) {
            context.emit("sample", { index }, { retain: true, batched: true });
        }

        context.addHandler("check", (params) => PagePlugin.check(context, params));
        context.addHandler("fail", () => PagePlugin.fail());
        // JSON has no form for a `BigInt`, so the call fails with the error of its encoding.
        context.addHandler("unwritable", () => ({ count: 1n }));
        // The module of the plugin it depends on reaches it through the import map of the page.
        context.addHandler("dependency", (params) => ({ text: BasePlugin.describe(params.text) }));
        context.addHandler("sdk", () => ({ runs: globalThis.pageSdkRuns ?? 0 }));
        // The page answers this method only shortly after an input of the person, as the `userActivation` of the web part says.
        context.addHandler("press", () => ({ pressed: true }));
        context.addHandler("followPushes", () => PagePlugin.followPushes(context));
    }

    // The page stops this plugin before the plugin it depends on, and the check reads the order from the page once the runtime ended.
    stop(context) {
        globalThis.haylenStoppedPlugins = [...(globalThis.haylenStoppedPlugins ?? []), context.id];
    }

    static async followPushes(context) {
        await context.serviceWorker();
        navigator.serviceWorker.addEventListener("message", (event) => context.emit("pushed", { text: event.data.push }));
        return {};
    }

    static check(context, params) {
        try {
            context.require({ permissionsPolicy: params.features });
        } catch (error) {
            return { missing: error.data.missing.map((entry) => entry.name) };
        }

        return { missing: [] };
    }

    // An error of the page, such as the refusal of a browser API, carries a number as its code, which is no code of a failure.
    static fail() {
        throw new DOMException("The browser refused the request.", "NotAllowedError");
    }
}
