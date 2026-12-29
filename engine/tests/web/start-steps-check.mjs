// Opens the page of an app in a headless browser over its debugging protocol and follows the steps of the start that its console names, then prints what happened as JSON. With "started" the page starts the app, so its console names every step of the loader in order, each wait of the start of the runtime with its end and the start of the engine. With "heldRuntime" the browser never answers the download of the WebAssembly module, so the last step that the console names is that download. With "busyServer" the server refuses the first download of the package, and the app starts all the same, since the page asks again. With "failedConfiguration" the browser fails every download of "config.json", so the console holds the failure that the splash shows with its button. With "unreadableRuntime" the runtime script holds what the browser cannot read, as a script does in a browser that is too old for it, so the console holds the failure of the splash too. With "droppedConnection" the connection is slow and drops in the middle of the downloads, which start over, and the page then opens a second time with its files in the cache of the browser, and the bar of the splash only grows both times. With "missingPackage" the address names a package that the server lacks, so the page tells once why its app did not load, a restart of the app from its error screen tells it again, and the runtime then runs the package that the server has as "app.zip" through the editor contract.
// Run it with Node: `node start-steps-check.mjs <debugging port> <page address> <started|heldRuntime|busyServer|droppedConnection|failedConfiguration|unreadableRuntime|missingPackage>`.
import { CuttableWire } from "./support/cuttable-wire.mjs";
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
    // What the splash tells the person once every try of a download failed.
    static kDownloadFailure = "The app did not finish downloading. Check your connection to the internet and try again.";
    static kTryAgain = "document.getElementById('splash-retry').checkVisibility()";
    // How long the page of a download that never ends gets to name a later step, which it must not.
    static kQuietMilliseconds = 1000;
    static kHeld = { heldRuntime: "*haylen.wasm*", failedConfiguration: "*config.json*", unreadableRuntime: "*haylen.js*", busyServer: "*app.zip*" };
    // The failures that the splash shows and logs in the modes that cause one.
    static kFailures = { failedConfiguration: StartStepsCheck.kDownloadFailure, unreadableRuntime: "The app could not start.\n\nThe browser could not read the script \"haylen.js\"" };
    // The end of the address of the missing package, whose token the sentence leaves out, and what its server answered.
    static kMissingPackage = "/missing.zip\" did not download: The server answered 404";
    static kUnreadable = btoa("const = 1;");
    static kRuntime = "haylen.wasm";
    // The slow connection brings the runtime in about this time, and drops once the bar passed this share of the start.
    static kSlowSeconds = 6;
    static kDropPercent = 40;
    static kTriesAgain = "The page tries again in ";
    // Follows the width of the bar from the first element of the page on.
    static kFollowBar = `new MutationObserver(() => {
        const width = parseInt(document.getElementById("splash-bar")?.style.width ?? "", 10);
        if (!Number.isNaN(width) && width !== globalThis.barSteps.at(-1)) globalThis.barSteps.push(width);
    }).observe(document, { subtree: true, childList: true, attributes: true, attributeFilter: ["style"] }), globalThis.barSteps = [];`;

    constructor(session, mode) {
        this.session = session;
        this.mode = mode;
    }

    // The lines of the console at the level of debug messages, which the steps of the start are.
    steps() {
        return this.session.entries.filter((entry) => entry.type === "debug").map((entry) => entry.text);
    }

    // The browser holds every request of the pattern of the mode: it fails the download of the configuration, answers the runtime script with one that it cannot read, answers the first download of the package as a busy server does and never answers the download of the runtime.
    async hold() {
        const session = this.session;
        let refused = false;
        session.listen("Fetch.requestPaused", (params) => {
            if (this.mode === "busyServer") {
                session.send(refused ? "Fetch.continueRequest" : "Fetch.fulfillRequest", refused ? { requestId: params.requestId } : { requestId: params.requestId, responseCode: 503 });
                refused = true;
            } else if (this.mode === "failedConfiguration") {
                session.send("Fetch.failRequest", { requestId: params.requestId, errorReason: "Failed" });
            } else if (this.mode === "unreadableRuntime") {
                session.expectedException = "SyntaxError";
                session.send("Fetch.fulfillRequest", { requestId: params.requestId, responseCode: 200, responseHeaders: [{ name: "Content-Type", value: "text/javascript" }], body: StartStepsCheck.kUnreadable });
            }
        });
        await session.send("Fetch.enable", { patterns: [{ urlPattern: StartStepsCheck.kHeld[this.mode] }] });
    }

    // The callback "onError" shows on the splash, whose failure reaches the console, so the lines of the splash count its calls.
    async followMissingPackage() {
        const session = this.session;
        if (!(await session.stepOnLine("told why the app did not load", StartStepsCheck.kMissingPackage, { since: 0, seconds: 60 }))) {
            return;
        }

        session.step("told why again after a restart", await this.restartRefusedApp());
        const run = `(async () => { const bytes = await (await fetch("app.zip")).arrayBuffer(); const { app, error } = await Module.haylen.editor.request("loadZip", { bytes }); return error?.message ?? app.name; })().catch((error) => error.message)`;
        session.step("ran another package", (await session.evaluate(run, { awaitPromise: true, seconds: 30 })) === "Haylen Web Loading");
        session.step("kept the token of the address to itself", !session.log.some((line) => line.includes("secret")));
        session.step("told the failure once", session.entries.filter((entry) => entry.type === "error" && entry.text.startsWith("The app could not start.")).length === 1);
    }

    // The error screen hears the key once it shows, which takes a few frames after the failure.
    async restartRefusedApp() {
        const session = this.session;
        for (let tries = 0; tries < 10; ++tries) {
            const since = session.log.length;
            await session.pressLetter("r");
            if (await session.waitForLine(StartStepsCheck.kMissingPackage, { since, seconds: 2 })) {
                return true;
            }
        }

        return false;
    }

    // Brings the page over a wire that the check cuts, at a speed that takes `kSlowSeconds` for the runtime, and answers the address of the page at its end of the wire.
    async slowDown(url) {
        const session = this.session;
        const address = new URL(url);
        const config = JSON.parse(await DevtoolsSession.ask(new URL("config.json", address).href));
        this.wire = await CuttableWire.open(Number(address.port), false);
        this.cached = false;
        session.listen("Network.responseReceived", ({ response }) => {
            this.cached ||= response.url.includes(StartStepsCheck.kRuntime) && response.fromDiskCache;
        });
        await session.addScript(StartStepsCheck.kFollowBar);
        await session.send("Network.enable");
        await session.send("Network.emulateNetworkConditions", { offline: false, latency: 0, downloadThroughput: config.sizes[StartStepsCheck.kRuntime] / StartStepsCheck.kSlowSeconds, uploadThroughput: -1 });
        address.port = this.wire.address;
        return address.href;
    }

    // Waits until the app started and tells whether the bar only grew to its end.
    async stepOnBar(name, since) {
        const session = this.session;
        if (await session.stepOnLine("started " + name, StartStepsCheck.kEngine, { since, seconds: 60 })) {
            const widths = await session.evaluate("globalThis.barSteps");
            session.log.push("The bar showed " + widths.join(", ") + ".");
            session.step("only grew " + name, widths.at(-1) === 100 && widths.every((width, index) => index === 0 || width > widths[index - 1]));
        }
    }

    async followDroppedConnection(url) {
        const session = this.session;
        const dropped = await session.evaluate(`new Promise((resolve) => { const wait = () => (globalThis.barSteps.at(-1) >= ${StartStepsCheck.kDropPercent} ? resolve(true) : setTimeout(wait, 20)); wait(); })`, { awaitPromise: true, seconds: 30 });
        const since = session.log.length;
        this.wire.cut();
        session.step("dropped the connection in the middle", dropped === true && (await session.waitForLine(StartStepsCheck.kTriesAgain, { since, seconds: 10 })));
        this.wire.mend();
        await this.stepOnBar("over the connection that dropped", since);

        const again = session.log.length;
        await session.navigate(url);
        await this.stepOnBar("from the cache of the browser", again);
        session.step("took the runtime from the cache", this.cached);
    }

    async follow(url) {
        const session = this.session;
        if (this.mode === "droppedConnection") {
            await this.followDroppedConnection(url);
            return;
        }

        if (this.mode === "missingPackage") {
            await this.followMissingPackage();
            return;
        }

        const failure = StartStepsCheck.kFailures[this.mode];
        if (failure !== undefined) {
            await session.stepOnLine("logged the failure", failure, { since: 0, seconds: 30 });
            session.step("offered to try again", await session.evaluate(StartStepsCheck.kTryAgain));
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
        const failure = mode === "missingPackage" ? StartStepsCheck.kMissingPackage : StartStepsCheck.kFailures[mode];
        session.failsOn = (entry) => (entry.type === "error" && !(failure !== undefined && entry.text.includes(failure)) ? entry.text : null);
        const check = new StartStepsCheck(session, mode);
        let page = url;
        if (StartStepsCheck.kHeld[mode] !== undefined) {
            await check.hold();
        } else if (mode === "droppedConnection") {
            page = await check.slowDown(url);
        }

        await session.navigate(page);
        await check.follow(page);
        DevtoolsSession.print(session.report());
    }
}

await StartStepsCheck.run(process.argv.slice(2));
