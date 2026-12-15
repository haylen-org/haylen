// A session of the debugging protocol of a headless browser, which every browser check of the web drives: it sends the commands of the protocol, follows the console and the uncaught exceptions of the page and of its workers, waits for lines of the log within a bound, records the steps of a check and prints its report as JSON.
export class DevtoolsSession {
    // The pause between the press and the release of a key, and after the release, so the page handles each event before the next one.
    static kKeyMilliseconds = 100;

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
        // Tells whether a line of the console fails the check, and with which text, by default every error of the console.
        this.failsOn = (entry) => (entry.type === "error" ? entry.text : null);
        socket.onmessage = (event) => this.receive(JSON.parse(event.data));
    }

    static pause(milliseconds) {
        return new Promise((resolve) => setTimeout(resolve, milliseconds));
    }

    static async connect(address) {
        const socket = new WebSocket(address);
        await new Promise((resolve) => (socket.onopen = resolve));
        return socket;
    }

    // Attaches to the page that the browser opened and follows its console and the consoles of the workers that it starts, before the check navigates.
    static async attach(port) {
        const version = await (await fetch(`http://127.0.0.1:${port}/json/version`)).json();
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
        const target = await (await fetch(`http://127.0.0.1:${port}/json/new?about:blank`, { method: "PUT" })).json();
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

    send(method, params = {}, sessionId = this.sessionId) {
        return new Promise((resolve) => {
            this.nextId += 1;
            this.pending.set(this.nextId, resolve);
            const message = sessionId ? { id: this.nextId, method, params, sessionId } : { id: this.nextId, method, params };
            this.socket.send(JSON.stringify(message));
        });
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
        this.fail(description);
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

    // Runs the expression in the page, or in the worker whose session `sessionId` names.
    async evaluate(expression, { awaitPromise = false, sessionId = this.sessionId } = {}) {
        const answer = await this.send("Runtime.evaluate", { expression, awaitPromise, returnByValue: true }, sessionId);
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

    // The report of a check that follows steps: the steps it reached, the warnings and the first failure of the page, and every line of its log.
    report(extra = {}) {
        return { steps: this.steps, warnings: this.warnings, failure: this.failure, log: this.log, ...extra };
    }

    static print(report) {
        console.log(JSON.stringify(report));
        process.exit(0);
    }

    // Closes the page that `open` made and the connection to it.
    async close() {
        await fetch(`http://127.0.0.1:${this.port}/json/close/${this.target.id}`);
        this.socket.close();
    }
}
