// Opens the page of the memory check of the web in a headless browser over its debugging protocol, follows the page and its workers until the app logs that it downloaded the large file or failed, and prints what it measured as JSON: the bytes that the page and its workers received, whether the medium file came down, the peak of the memory of WebAssembly, and the memory behind the array buffers of the page and its workers once the browser collected their garbage. With "memory" the page runs as in a browser that keeps no files for it, and with "missing" as on a site whose worker of the content store does not load.
// Run it with Node: `node memory-check.mjs <debugging port> <page address> <seconds> <files|memory|missing>`.
import { DevtoolsSession } from "./support/devtools-session.mjs";

class MemoryCheck {
    static kMissingWorker = "const PageWorker = Worker; window.Worker = class extends PageWorker { constructor(url, options) { super(String(url).replace('haylen-content-store.js', 'missing-content-store.js'), options); } };";
    static kMedium = "The memory check downloaded the medium file";
    static kLarge = "The memory check downloaded the large file";
    static kKeptLogLines = 20;

    constructor(session) {
        this.session = session;
        this.sessions = new Set([""]);
        // The requests that run, by the id that the browser gives each one across the page and its workers, with the bytes that their data brought so far.
        this.requests = new Map();
        this.result = { receivedBytes: 0, peakWasmBytes: 0, buffersAfterCollection: 0, downloadedMedium: false, finished: false };
        session.onStall = () => DevtoolsSession.print(this.report());
        session.listen("console", (entry) => this.heard(entry.text));
        session.listen("Target.attachedToTarget", (params) => this.follow(params.sessionId));
        session.listen("Network.requestWillBeSent", (params) => this.requests.set(params.requestId, 0));
        session.listen("Network.dataReceived", (params) => this.requests.set(params.requestId, (this.requests.get(params.requestId) ?? 0) + params.encodedDataLength));
        session.listen("Network.loadingFinished", (params) => this.finished(params.requestId, params.encodedDataLength));
        // The browser may report a request whose whole body the page read as cancelled, so the bytes that its data brought still count.
        session.listen("Network.loadingFailed", (params) => this.finished(params.requestId, this.requests.get(params.requestId) ?? 0));
    }

    finished(requestId, bytes) {
        this.requests.delete(requestId);
        this.result.receivedBytes += bytes;
    }

    heard(text) {
        if (text.includes(MemoryCheck.kMedium)) {
            this.result.downloadedMedium = true;
        } else if (text.includes(MemoryCheck.kLarge)) {
            this.result.finished = true;
        }
    }

    async follow(sessionId) {
        const session = this.session;
        this.sessions.add(sessionId);
        await session.send("Runtime.enable", {}, sessionId);
        await session.send("Network.enable", {}, sessionId);
        await session.send("Target.setAutoAttach", { autoAttach: true, waitForDebuggerOnStart: false, flatten: true }, sessionId);
        await session.send("Runtime.runIfWaitingForDebugger", {}, sessionId);
    }

    async measureWasm() {
        const memory = await this.session.evaluate("typeof HEAPU8 === 'undefined' ? 0 : HEAPU8.length");
        this.result.peakWasmBytes = Math.max(this.result.peakWasmBytes, memory ?? 0);
    }

    // The memory of WebAssembly only grows, so its size once the check ends is its peak, which the sizes before it give for a page that stops answering.
    async measure(seconds) {
        const session = this.session;
        const deadline = Date.now() + seconds * 1000;
        while (!this.result.finished && !session.failure && Date.now() < deadline) {
            await this.measureWasm();
            await DevtoolsSession.pause(250);
        }
        await this.measureWasm();

        // The page may log that the download ended before the debugging protocol reports the end of its last requests, so the received bytes count once no request runs.
        const settled = Date.now() + 10000;
        while (this.result.finished && this.requests.size > 0 && Date.now() < settled) {
            await DevtoolsSession.pause(100);
        }

        // Array buffers that nothing holds stay until the browser collects them, so the ones that the page and its workers keep show once it did.
        for (const sessionId of this.sessions) {
            await session.send("HeapProfiler.collectGarbage", {}, sessionId);
            this.result.buffersAfterCollection += (await session.send("Runtime.getHeapUsage", {}, sessionId)).backingStorageSize ?? 0;
        }
    }

    static async run([port, url, seconds, store]) {
        const session = await DevtoolsSession.open(port);
        const check = new MemoryCheck(session);
        await check.follow("");
        if (store === "memory") {
            await session.send("Page.enable");
            await session.addScript("delete StorageManager.prototype.getDirectory;");
        } else if (store === "missing") {
            await session.send("Page.enable");
            await session.addScript(MemoryCheck.kMissingWorker);
        }

        await session.navigate(url);
        await check.measure(Number(seconds));
        await session.close();
        DevtoolsSession.print(check.report());
    }

    report() {
        const session = this.session;
        return { ...this.result, failure: session.failure, stalled: session.stalled, log: session.log.slice(-MemoryCheck.kKeptLogLines) };
    }
}

await MemoryCheck.run(process.argv.slice(2));
