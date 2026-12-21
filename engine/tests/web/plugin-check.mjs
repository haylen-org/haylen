// Opens the page of the plugin check in a headless browser over its debugging protocol, with a permissions policy that governs only the feature "camera" and refuses it, and prints what happened as JSON. The plugin of the app requires "camera" and "web-share", and the check expects the page to lack "camera" alone, since a feature that the policy of the browser does not govern is left to the error of its API. Then the plugin throws an error of the page, which must fail its call with the code "exception" and the name of the error in "data.type", and answers with a result that JSON cannot carry, which must fail the same way with the type "TypeError". Then the plugin answers through the web module of the plugin it depends on, then the app must hear the newest 32 of the 40 events that the plugin sent before the app started, and last a dispose of the runtime must stop the plugin before the plugin it depends on.
// Run it with Node: `node plugin-check.mjs <debugging port> <page address>`.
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
    ];

    // The editor contract disposes of the runtime, which stops the plugins, the last that started first.
    static kDispose = `Module.haylen.editor.dispose().then(() => (globalThis.haylenStoppedPlugins ?? []).join(", "))`;

    static async run([port, url]) {
        const session = await DevtoolsSession.attach(port);
        await session.addScript(PluginCheck.kPolicy);
        await session.navigate(url);

        if (await session.stepOnLine("checked", "The plugin check found these features missing:", { since: 0, seconds: 60 })) {
            await session.stepOnLine("lacks only the governed feature", "The plugin check found these features missing: camera.", { since: 0, seconds: 1 });
        }

        for (const [name, line] of PluginCheck.kAnswers) {
            await session.stepOnLine(name, line, { since: 0 });
        }

        const stopped = await session.evaluate(PluginCheck.kDispose, { awaitPromise: true, seconds: 30 });
        session.step("stops its plugins in the reverse order of their start", stopped === "page-plugin, base-plugin");
        DevtoolsSession.print(session.report());
    }
}

await PluginCheck.run(process.argv.slice(2));
