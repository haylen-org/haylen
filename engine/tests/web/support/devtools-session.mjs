import { DriverReport } from "./driver-report.mjs";

// A session of the debugging protocol of a headless browser, which every browser check of the web drives: it sends the commands of the protocol, each within a bound, follows the console and the uncaught exceptions of the page and of its workers, waits for lines of the log within a bound, records the steps of a check and prints its report as JSON.
export class DevtoolsSession {
    // The pause between the press and the release of a key, and after the release, so the page handles each event before the next one.
    static kKeyMilliseconds = 100;
    // The browser answers every command of its debugging protocol within this time, and an evaluation that awaits a promise of the page within this time after the seconds of its own bound, while a browser or a page that stops answering ends the check.
    static kAnswerSeconds = 30;

    constructor(socket, sessionId) {
        this.socket = socket;
        this.sessionId = sessionId;
        this.nextId = 0;
        this.pending = new Map();
        this.listeners = new Map();
        this.waiters = [];
        this.log = [];
        this.entries = [];
        this.warnings = [];
        this.exceptions = [];
        this.steps = [];
        this.workers = [];
        this.failure = null;
        this.stalled = null;
        // Tells whether a line of the console fails the check, and with which text, by default every error of the console.
        this.failsOn = (entry) => (entry.type === "error" ? entry.text : null);
        // The start of the text of an exception that a check causes itself, so it does not fail the check.
        this.expectedException = null;
        // Ends the check once a command went without an answer, by default with the report of the steps that it reached and the sentence that says which command, and the page then can no longer tell what it shows.
        this.onStall = () => DevtoolsSession.print(this.report());
        socket.onmessage = (event) => this.receive(JSON.parse(event.data));
    }

    static pause(milliseconds) {
        return new Promise((resolve) => setTimeout(resolve, milliseconds));
    }

    // Settles as the promise does, or fails with the sentence once the seconds passed.
    static within(promise, seconds, sentence) {
        let timer;
        const expired = new Promise((_, reject) => (timer = setTimeout(() => reject(new Error(sentence)), seconds * 1000)));
        return Promise.race([promise, expired]).finally(() => clearTimeout(timer));
    }

    // Asks an endpoint of the browser over HTTP and answers the text of its answer.
    static async ask(address, options = {}) {
        const sentence = `The browser did not answer \`${address}\` within ${DevtoolsSession.kAnswerSeconds} seconds.`;
        const answer = await fetch(address, { ...options, signal: AbortSignal.timeout(DevtoolsSession.kAnswerSeconds * 1000) }).catch((error) => {
            throw error.name === "TimeoutError" ? new Error(sentence) : error;
        });
        return answer.text();
    }

    static async connect(address) {
        const socket = new WebSocket(address);
        const opened = new Promise((resolve, reject) => {
            socket.onopen = resolve;
            socket.onerror = () => reject(new Error(`The debugging protocol of the browser at \`${address}\` refused the connection.`));
        });
        await DevtoolsSession.within(opened, DevtoolsSession.kAnswerSeconds, `The debugging protocol of the browser at \`${address}\` did not open within ${DevtoolsSession.kAnswerSeconds} seconds.`);
        return socket;
    }

    // Attaches to the page that the browser opened and follows its console and the consoles of the workers that it starts, before the check navigates.
    static async attach(port) {
        const version = JSON.parse(await DevtoolsSession.ask(`http://127.0.0.1:${port}/json/version`));
        const session = new DevtoolsSession(await DevtoolsSession.connect(version.webSocketDebuggerUrl), undefined);
        const page = (await session.send("Target.getTargets")).targetInfos.find((target) => target.type === "page");
        const { sessionId } = await session.send("Target.attachToTarget", { targetId: page.targetId, flatten: true });
        session.sessionId = sessionId;
        session.pageTarget = page.targetId;
        session.listen("Target.attachedToTarget", (params) => session.followWorker(params));
        await session.send("Runtime.enable");
        await session.send("Target.setAutoAttach", { autoAttach: true, waitForDebuggerOnStart: false, flatten: true });
        await session.send("Page.enable");
        return session;
    }

    // Opens a page of its own in the browser and talks to it alone, without a session of the browser, as the checks that measure a page from its start do.
    static async open(port) {
        const target = JSON.parse(await DevtoolsSession.ask(`http://127.0.0.1:${port}/json/new?about:blank`, { method: "PUT" }));
        const session = new DevtoolsSession(await DevtoolsSession.connect(target.webSocketDebuggerUrl), "");
        session.target = target;
        session.port = port;
        return session;
    }

    // The runtime of the Worker mode and the worker of the content store log in their workers, whose consoles the check follows like the console of the page, and whose sessions a check reaches to run code in them.
    followWorker(params) {
        if (params.targetInfo.type === "worker") {
            this.workers.push(params.sessionId);
            this.send("Runtime.enable", {}, params.sessionId);
        }
    }

    // Sends a command and answers its result once the browser answers within the seconds, and otherwise ends the check through `onStall`.
    send(method, params = {}, sessionId = this.sessionId, seconds = DevtoolsSession.kAnswerSeconds) {
        return new Promise((resolve) => {
            this.nextId += 1;
            const id = this.nextId;
            const timer = setTimeout(() => this.stall(id, method, seconds), seconds * 1000);
            this.pending.set(id, (result) => {
                clearTimeout(timer);
                resolve(result);
            });
            const message = sessionId ? { id, method, params, sessionId } : { id, method, params };
            this.socket.send(JSON.stringify(message));
        });
    }

    stall(id, method, seconds) {
        this.pending.delete(id);
        if (this.stalled) {
            return;
        }

        this.stalled = `The browser did not answer the command "${method}" of its debugging protocol within ${seconds} seconds.`;
        this.onStall();
    }

    // Hears every event of the protocol with the method, with its parameters and the session that sent it, and every line of the console as `{type, text}` with the method `console`.
    listen(method, listener) {
        if (!this.listeners.has(method)) {
            this.listeners.set(method, []);
        }

        this.listeners.get(method).push(listener);
    }

    receive(message) {
        if (message.id && this.pending.has(message.id)) {
            this.pending.get(message.id)(message.result ?? { exceptionDetails: message.error });
            this.pending.delete(message.id);
            return;
        }

        if (message.method === "Runtime.consoleAPICalled") {
            this.heard(message.params);
        } else if (message.method === "Runtime.exceptionThrown") {
            this.thrown(message.params.exceptionDetails);
        }

        for (const listener of this.listeners.get(message.method) ?? []) {
            listener(message.params, message.sessionId);
        }
    }

    heard(params) {
        const text = params.args.map((arg) => arg.value ?? arg.description ?? "").join(" ");
        const entry = { type: params.type, text };
        this.log.push(text);
        this.entries.push(entry);
        if (params.type === "warning") {
            this.warnings.push(text);
        }

        this.fail(this.failsOn(entry));

        for (const listener of this.listeners.get("console") ?? []) {
            listener(entry);
        }

        for (const waiter of this.waiters.splice(0)) {
            if (text.includes(waiter.text)) {
                waiter.resolve(true);
            } else {
                this.waiters.push(waiter);
            }
        }
    }

    thrown(details) {
        const description = details.exception?.description ?? details.text;
        this.exceptions.push(`${description} at ${details.url ?? "the page"}:${details.lineNumber}:${details.columnNumber}`);
        if (this.expectedException === null || !description.startsWith(this.expectedException)) {
            this.fail(description);
        }
    }

    // Keeps the first failure of the check.
    fail(text) {
        if (text && !this.failure) {
            this.failure = text;
        }
    }

    // Waits for a line of the log that holds the text, among the lines from the one at `since` on, and answers whether it came within the seconds.
    waitForLine(text, { since = this.log.length, seconds = 10 } = {}) {
        return new Promise((resolve) => {
            const check = () => this.log.slice(since).some((line) => line.includes(text));
            if (check()) {
                resolve(true);
                return;
            }

            this.waiters.push({ text, resolve });
            setTimeout(() => resolve(check()), seconds * 1000);
        });
    }

    step(name, reached) {
        this.steps.push({ name, reached });
        return reached;
    }

    // Records whether a line of the log that holds the text came within the seconds.
    async stepOnLine(name, text, options = {}) {
        return this.step(name, await this.waitForLine(text, options));
    }

    // Runs the expression in the page, or in the worker whose session `sessionId` names, and an evaluation that awaits a promise waits for it as long as the seconds of its own bound. An expression that throws or whose promise rejects answers nothing, with its error in the log.
    async evaluate(expression, { awaitPromise = false, sessionId = this.sessionId, seconds = 0 } = {}) {
        const answer = await this.send("Runtime.evaluate", { expression, awaitPromise, returnByValue: true }, sessionId, seconds + DevtoolsSession.kAnswerSeconds);
        const failure = answer.exceptionDetails;
        if (failure) {
            this.log.push(`An expression of the check failed: ${failure.exception?.description ?? failure.text ?? failure.message}`);
            return undefined;
        }

        return answer.result?.value;
    }

    // Runs a script in the page before any script of its own.
    addScript(source) {
        return this.send("Page.addScriptToEvaluateOnNewDocument", { source });
    }

    navigate(url) {
        return this.send("Page.navigate", { url });
    }

    // A key of the debugging protocol counts as an input of the person, which the browser wants shortly before it grants what a person asks for, such as fullscreen.
    async pressKey(key, code, keyCode) {
        for (const type of ["keyDown", "keyUp"]) {
            await this.send("Input.dispatchKeyEvent", { type, key, code, windowsVirtualKeyCode: keyCode });
            await DevtoolsSession.pause(DevtoolsSession.kKeyMilliseconds);
        }
    }

    pressLetter(letter) {
        return this.pressKey(letter, `Key${letter.toUpperCase()}`, letter.toUpperCase().charCodeAt(0));
    }

    pressSpace() {
        return this.pressKey(" ", "Space", 32);
    }

    // The report of a check that follows steps: the steps it reached, the warnings and the first failure of the page, the command that the browser did not answer, and every line of its log.
    report(extra = {}) {
        return { steps: this.steps, warnings: this.warnings, failure: this.failure, stalled: this.stalled, log: this.log, ...extra };
    }

    static print(report) {
        DriverReport.print(report);
    }

    // Closes the page that `open` made and the connection to it.
    async close() {
        await DevtoolsSession.ask(`http://127.0.0.1:${this.port}/json/close/${this.target.id}`);
        this.socket.close();
    }
}
