// Opens the page of the plugin library check in a headless browser over its debugging protocol and follows its log, then prints what happened as JSON. The engine part of the plugin of the app, which the page loaded as a side module, must answer a call of the app, and answer again once a key restarted the app, whose new engine takes the same module. Then the editor contract replaces the engine parts between two runs: an empty list leaves the call of the app without an answer, and the side module answers again from its address and, as another version of the module, from its bytes. With a count of loads it measures the start of the app over that many loads of the page instead.
// Run it with Node: `node plugin-library-check.mjs <debugging port> <page address> [loads]`.
import { DevtoolsSession } from "./support/devtools-session.mjs";

class PluginLibraryCheck {
    static kAnswer = "The engine part answered 42 in frame one or later.";
    static kStarted = "The app started after ";
    static kModule = "libhaylen-plugin-loaded-part.so";
    // The bytes of the side module with an empty custom section at their end, which a WebAssembly module ignores, so the runtime takes them for another version of the module.
    static kOtherVersion = `new Uint8Array([...new Uint8Array(await (await fetch("${PluginLibraryCheck.kModule}")).arrayBuffer()), 0, 1, 0])`;

    static async run([port, url, loads]) {
        const session = await DevtoolsSession.attach(port);
        if (loads !== undefined) {
            DevtoolsSession.print(session.report({ starts: await PluginLibraryCheck.measure(session, url, Number(loads)) }));
            return;
        }

        await session.navigate(url);
        if (await session.stepOnLine("answered through the engine part", PluginLibraryCheck.kAnswer, { since: 0, seconds: 60 })) {
            const since = session.log.length;
            await session.pressLetter("r");
            await session.stepOnLine("answered again after a restart", PluginLibraryCheck.kAnswer, { since, seconds: 30 });
            await PluginLibraryCheck.replace(session, "let go of the engine part", "", "No engine part answered");
            await PluginLibraryCheck.replace(session, "answered through the engine part of the editor", `"${PluginLibraryCheck.kModule}"`, PluginLibraryCheck.kAnswer);
            await PluginLibraryCheck.replace(session, "answered through another version of the engine part", PluginLibraryCheck.kOtherVersion, PluginLibraryCheck.kAnswer);
        }

        DevtoolsSession.print(session.report());
    }

    // Gives the page the engine module of the expression as the engine part of the plugin, or none for an empty one, runs the app again and waits for the line that it then logs.
    static async replace(session, name, module, line) {
        const since = session.log.length;
        const plugins = module === "" ? "[]" : `[{ id: "loaded-part", engineModule: ${module} }]`;
        const script = `(async () => { const editor = Module.haylen.editor; await editor.request("plugins", { plugins: ${plugins} }); await editor.request("run"); return ""; })().catch((error) => error.message)`;
        session.fail(await session.evaluate(script, { awaitPromise: true, seconds: 60 }));
        await session.stepOnLine(name, line, { since, seconds: 30 });
    }

    // The milliseconds from the start of each load of the page to the start of its app.
    static async measure(session, url, loads) {
        const starts = [];
        for (let load = 0; load < loads; ++load) {
            const since = session.log.length;
            await session.navigate(url);
            if (!(await session.stepOnLine("started the app", PluginLibraryCheck.kStarted, { since, seconds: 60 }))) {
                break;
            }

            const line = session.log.slice(since).find((entry) => entry.includes(PluginLibraryCheck.kStarted));
            starts.push(parseInt(line.slice(line.indexOf(PluginLibraryCheck.kStarted) + PluginLibraryCheck.kStarted.length), 10));
        }

        return starts;
    }
}

await PluginLibraryCheck.run(process.argv.slice(2));
