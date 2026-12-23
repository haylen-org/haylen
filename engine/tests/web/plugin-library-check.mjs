// Opens the page of the plugin library check in a headless browser over its debugging protocol and follows its log, then prints what happened as JSON. The engine part of the plugin of the app, which the page loaded as a side module, must answer a call of the app, and answer again once a key restarted the app, whose new engine takes the same module.
// Run it with Node: `node plugin-library-check.mjs <debugging port> <page address>`.
import { DevtoolsSession } from "./support/devtools-session.mjs";

class PluginLibraryCheck {
    static kAnswer = "The engine part answered 42 in frame one or later.";

    static async run([port, url]) {
        const session = await DevtoolsSession.attach(port);
        await session.navigate(url);
        if (await session.stepOnLine("answered through the engine part", PluginLibraryCheck.kAnswer, { since: 0, seconds: 60 })) {
            const since = session.log.length;
            await session.pressLetter("r");
            await session.stepOnLine("answered again after a restart", PluginLibraryCheck.kAnswer, { since, seconds: 30 });
        }

        DevtoolsSession.print(session.report());
    }
}

await PluginLibraryCheck.run(process.argv.slice(2));
