// Opens the page of an app in a headless browser over its debugging protocol and follows the steps of the start that its console names, then prints what happened as JSON. With "started" the page starts the app, so its console names every step of the loader in order, each wait of the start of the runtime with its end and the start of the engine. With "heldRuntime" the browser never answers the download of the WebAssembly module, so the last step that the console names is that download. With "failedConfiguration" the browser fails the download of "config.json", so the console holds the failure that the splash shows. With "unreadableRuntime" the runtime script holds what the browser cannot read, as a script does in a browser that is too old for it, so the console holds the failure of the splash too.
// Run it with Node: `node start-steps-check.mjs <debugging port> <page address> <started|heldRuntime|failedConfiguration|unreadableRuntime>`.
import { DevtoolsSession } from "./support/devtools-session.mjs";

class StartStepsCheck {
    // The steps that the loader of the page names before it hands the downloads to the runtime, in their order.
    static kLoaderSteps = [
        "The page loads the configuration of the app.",
        "The page loads the logo of the splash.",
        "The page checks which graphics APIs the browser offers.",
        "The page downloads the runtime and the files of the app.",
        "The page starts the runtime.",
    ];
    static kWaits = /^The start of the app waits for (.+)\.$/;
    static kEnded = "The start of the app no longer waits for ";
    static kEngine = "The runtime started the engine, which opens the graphics device of the app.";
    static kConfigurationFailure = "The app configuration could not be loaded.";
    // How long the page of a download that never ends gets to name a later step, which it must not.
    static kQuietMilliseconds = 1000;
    static kHeld = { heldRuntime: "*haylen.wasm*", failedConfiguration: "*config.json*", unreadableRuntime: "*haylen.js*" };
    // The failures that the splash shows and logs in the modes that cause one.
    static kFailures = { failedConfiguration: StartStepsCheck.kConfigurationFailure, unreadableRuntime: "The app could not start.\n\nThe browser could not read the script \"haylen.js\"" };
    static kUnreadable = btoa("const = 1;");

    constructor(session, mode) {
        this.session = session;
        this.mode = mode;
    }

    // The lines of the console at the level of debug messages, which the steps of the start are.
    steps() {
        return this.session.entries.filter((entry) => entry.type === "debug").map((entry) => entry.text);
    }

    // The browser holds every request of the pattern of the mode: it fails the download of the configuration, answers the runtime script with one that it cannot read and never answers the download of the runtime.
    async hold() {
        const session = this.session;
        session.listen("Fetch.requestPaused", (params) => {
            if (this.mode === "failedConfiguration") {
                session.send("Fetch.failRequest", { requestId: params.requestId, errorReason: "Failed" });
            } else if (this.mode === "unreadableRuntime") {
                session.expectedException = "SyntaxError";
                session.send("Fetch.fulfillRequest", { requestId: params.requestId, responseCode: 200, responseHeaders: [{ name: "Content-Type", value: "text/javascript" }], body: StartStepsCheck.kUnreadable });
            }
        });
        await session.send("Fetch.enable", { patterns: [{ urlPattern: StartStepsCheck.kHeld[this.mode] }] });
    }

    async follow() {
        const session = this.session;
        const failure = StartStepsCheck.kFailures[this.mode];
        if (failure !== undefined) {
            await session.stepOnLine("logged the failure", failure, { since: 0, seconds: 30 });
            return;
        }

        const loaderSteps = StartStepsCheck.kLoaderSteps;
        if (this.mode === "heldRuntime") {
            const download = loaderSteps[3];
            if (await session.stepOnLine("named the download", download, { since: 0, seconds: 30 })) {
                await DevtoolsSession.pause(StartStepsCheck.kQuietMilliseconds);
                session.step("stopped at the download", JSON.stringify(this.steps()) === JSON.stringify(loaderSteps.slice(0, 4)));
            }
            return;
        }

        if (!(await session.stepOnLine("named the start of the engine", StartStepsCheck.kEngine, { since: 0, seconds: 60 }))) {
            return;
        }

        const steps = this.steps();
        session.step("named the steps of the loader in order", JSON.stringify(steps.filter((step) => loaderSteps.includes(step))) === JSON.stringify(loaderSteps));
        const engine = steps.indexOf(StartStepsCheck.kEngine);
        const waits = steps.map((step, index) => ({ index, purpose: step.match(StartStepsCheck.kWaits)?.[1] })).filter((wait) => wait.purpose !== undefined);
        const ended = (wait) => {
            const end = steps.indexOf(StartStepsCheck.kEnded + wait.purpose + ".");
            return end > wait.index && end < engine;
        };
        session.step("ended every wait of the start before the engine started", waits.length > 0 && waits.every(ended));
    }

    static async run([port, url, mode]) {
        const session = await DevtoolsSession.attach(port);
        const failure = StartStepsCheck.kFailures[mode];
        session.failsOn = (entry) => (entry.type === "error" && !(failure !== undefined && entry.text.startsWith(failure)) ? entry.text : null);
        const check = new StartStepsCheck(session, mode);
        if (mode !== "started") {
            await check.hold();
        }

        await session.navigate(url);
        await check.follow();
        DevtoolsSession.print(session.report());
    }
}

await StartStepsCheck.run(process.argv.slice(2));
