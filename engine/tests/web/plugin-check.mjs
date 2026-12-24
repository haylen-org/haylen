// Opens the page of the plugin check in a headless browser over its debugging protocol, with a permissions policy that governs only the feature "camera" and refuses it, and prints what happened as JSON. The plugin of the app requires "camera" and "web-share", and the check expects the page to lack "camera" alone, since a feature that the policy of the browser does not govern is left to the error of its API. Then the plugin throws an error of the page, which must fail its call with the code "exception" and the name of the error in "data.type", and answers with a result that JSON cannot carry, which must fail the same way with the type "TypeError". Then the plugin answers through the web module of the plugin it depends on, then the app must hear the newest 32 of the 40 events that the plugin sent before the app started, the script of the SDK of the plugin must have run once, a method that needs an input of the person must fail with the code "denied" without one and answer after a key, a push message that the browser delivers to the service worker of the site must reach the app, and last a dispose of the runtime must stop the plugin before the plugin it depends on. With "changedScript" the browser answers the script of the SDK with other content than its hash, so the script must not run and the app must not start, with an error that names the script.
// Run it with Node: `node plugin-check.mjs <debugging port> <page address> <plugins|changedScript>`.
import { DevtoolsSession } from "./support/devtools-session.mjs";

class PluginCheck {
    // The policy of the page governs "camera" alone and refuses it, as a page in a frame without "allow=camera" sees it, and like the policies of browsers it allows no feature that it does not govern.
    static kPolicy = `{
        const policy = { features: () => ["camera"], allowedFeatures: () => [], allowsFeature: () => false };
        Object.defineProperty(Document.prototype, "permissionsPolicy", { get: () => policy });
        Object.defineProperty(Document.prototype, "featurePolicy", { get: () => policy });
    }`;

    // The lines of the app after the check of the features, which the app logs in any order.
    static kAnswers = [
        ["fails an error of the page as an exception", 'The error of the page failed with the code "exception" and the type "NotAllowedError".'],
        ["fails a result that JSON cannot carry as an exception", 'The result that JSON cannot carry failed with the code "exception" and the type "TypeError".'],
        ["reaches the module of its dependency", "The dependency answered: Hello, as the web module of base-plugin wrote it for the call 1."],
        ["kept the newest events before the app started", "The app heard 32 samples sent before it started, from 8 to 39."],
        ["ran the script of its SDK once", "The script of the SDK ran 1 times."],
        ["refused a call without an input of the person", 'The call without an input of the person failed with the code "denied"'],
    ];

    static kScript = "plugin-scripts/page-plugin/web/page-sdk.js";
    static kStartFailure = "The app could not start.";
    static kPush = "The build is ready.";

    // The editor contract disposes of the runtime, which stops the plugins, the last that started first.
    static kDispose = `Module.haylen.editor.request("dispose").then(() => (globalThis.haylenStoppedPlugins ?? []).join(", "))`;

    constructor(session, url) {
        this.session = session;
        this.url = url;
    }

    // The registration of the service worker of the site, whose id the browser wants with a push message, or nothing when none came within the seconds.
    async findRegistration(seconds) {
        let found;
        this.session.listen("ServiceWorker.workerRegistrationUpdated", ({ registrations }) => {
            found = registrations.find((registration) => !registration.isDeleted) ?? found;
        });
        await this.session.send("ServiceWorker.enable");
        for (const deadline = Date.now() + seconds * 1000; found === undefined && Date.now() < deadline; ) {
            await DevtoolsSession.pause(100);
        }

        return found;
    }

    // The browser delivers the message as it delivers one of a push service, so the service worker of the site hears its event `push`.
    async deliverPush() {
        const session = this.session;
        if (!(await session.waitForLine("The app waits for push messages.", { since: 0, seconds: 30 }))) {
            return;
        }

        const registration = await this.findRegistration(10);
        if (registration) {
            await session.send("ServiceWorker.deliverPushMessage", { origin: new URL(this.url).origin, registrationId: registration.registrationId, data: PluginCheck.kPush });
        }
    }

    async followPlugins() {
        const session = this.session;
        await session.addScript(PluginCheck.kPolicy);
        await session.navigate(this.url);

        if (await session.stepOnLine("checked", "The plugin check found these features missing:", { since: 0, seconds: 60 })) {
            await session.stepOnLine("lacks only the governed feature", "The plugin check found these features missing: camera.", { since: 0, seconds: 1 });
        }

        for (const [name, line] of PluginCheck.kAnswers) {
            await session.stepOnLine(name, line, { since: 0 });
        }

        await this.deliverPush();
        await session.stepOnLine("heard a push message through the service worker of the site", `The app heard the push message "${PluginCheck.kPush}".`, { since: 0 });

        await session.pressLetter("g");
        await session.stepOnLine("answered a call after a key of the person", "The call after a key of the person answered.", { since: 0 });

        const stopped = await session.evaluate(PluginCheck.kDispose, { awaitPromise: true, seconds: 30 });
        session.step("stops its plugins in the reverse order of their start", stopped === "page-plugin, base-plugin");
    }

    // The failure of the start is what this mode expects, so it fails the check on every other error of the console alone.
    async followChangedScript() {
        const session = this.session;
        session.failsOn = (entry) => (entry.type === "error" && !entry.text.startsWith(PluginCheck.kStartFailure) ? entry.text : null);
        const body = Buffer.from("globalThis.pageSdkRuns = 100;").toString("base64");
        session.listen("Fetch.requestPaused", ({ requestId }) => session.send("Fetch.fulfillRequest", { requestId, responseCode: 200, responseHeaders: [{ name: "Content-Type", value: "text/javascript" }], body }));
        await session.send("Fetch.enable", { patterns: [{ urlPattern: `*${PluginCheck.kScript}*` }] });
        await session.navigate(this.url);

        if (await session.waitForLine(PluginCheck.kStartFailure, { since: 0, seconds: 60 })) {
            const failure = session.log.find((line) => line.startsWith(PluginCheck.kStartFailure));
            session.step("named the script and its hash", failure.includes(PluginCheck.kScript) && failure.includes('of the plugin "page-plugin" did not load') && failure.includes('its hash "sha384-'));
        }

        session.step("kept the script from running", (await session.evaluate("typeof globalThis.pageSdkRuns")) === "undefined");
        session.step("kept the app from starting", !(await session.waitForLine("The plugin check found", { since: 0, seconds: 2 })));
    }

    static async run([port, url, mode]) {
        const session = await DevtoolsSession.attach(port);
        const check = new PluginCheck(session, url);
        if (mode === "changedScript") {
            await check.followChangedScript();
        } else {
            await check.followPlugins();
        }

        DevtoolsSession.print(session.report());
    }
}

await PluginCheck.run(process.argv.slice(2));
