import { DriverReport } from "./driver-report.mjs";

// A session of WebDriver BiDi, the protocol through which the checks of the web drive a headless Firefox: it sends the commands of the protocol, each within a bound, follows the console of the page, records the steps of a check and prints its report as JSON in the shape of the reports of the debugging protocol of Chrome.
export class BidiSession {
    // The browser answers every command within this time, while a browser that stops answering ends the check.
    static kAnswerSeconds = 30;
    // The pause between the checks of a condition of the page that a check waits for.
    static kPollMilliseconds = 250;

    constructor(socket) {
        this.socket = socket;
        this.nextId = 0;
        this.pending = new Map();
        this.log = [];
        this.warnings = [];
        this.steps = [];
        this.failure = null;
        this.stalled = null;
        this.context = null;
        socket.onmessage = (event) => this.receive(JSON.parse(event.data));
    }

    static pause(milliseconds) {
        return new Promise((resolve) => setTimeout(resolve, milliseconds));
    }

    // Connects to the address that the browser printed, starts a session of the protocol, follows the console of every page and takes the page that the browser opened.
    static async attach(address) {
        const socket = new WebSocket(`${address}/session`);
        const opened = new Promise((resolve, reject) => {
            socket.onopen = resolve;
            socket.onerror = () => reject(new Error(`The WebDriver BiDi server of the browser at \`${address}\` refused the connection.`));
        });
        const session = new BidiSession(socket);
        let timer;
        const expired = new Promise((_, reject) => (timer = setTimeout(() => reject(new Error(`The WebDriver BiDi server of the browser at \`${address}\` did not open within ${BidiSession.kAnswerSeconds} seconds.`)), BidiSession.kAnswerSeconds * 1000)));
        await Promise.race([opened, expired]).finally(() => clearTimeout(timer));
        await session.send("session.new", { capabilities: {} });
        await session.send("session.subscribe", { events: ["log.entryAdded"] });
        const tree = await session.send("browsingContext.getTree", {});
        session.context = tree.contexts[0].context;
        return session;
    }

    // Sends a command and answers its result once the browser answers within the bound, and otherwise prints the report of the steps that the check reached with the command that the browser did not answer.
    send(method, params) {
        return new Promise((resolve) => {
            this.nextId += 1;
            const id = this.nextId;
            const timer = setTimeout(() => this.stall(id, method), BidiSession.kAnswerSeconds * 1000);
            this.pending.set(id, (message) => {
                clearTimeout(timer);
                if (message.type === "error") {
                    this.fail(`The browser refused the command "${method}" of WebDriver BiDi: ${message.message}`);
                }
                resolve(message.result ?? {});
            });
            this.socket.send(JSON.stringify({ id, method, params }));
        });
    }

    stall(id, method) {
        this.pending.delete(id);
        if (this.stalled) {
            return;
        }

        this.stalled = `The browser did not answer the command "${method}" of WebDriver BiDi within ${BidiSession.kAnswerSeconds} seconds.`;
        BidiSession.print(this.report());
    }

    receive(message) {
        if (message.id !== undefined && this.pending.has(message.id)) {
            this.pending.get(message.id)(message);
            this.pending.delete(message.id);
            return;
        }

        if (message.method !== "log.entryAdded") {
            return;
        }

        const entry = message.params;
        this.log.push(entry.text);
        if (entry.level === "warn") {
            this.warnings.push(entry.text);
        }
        if (entry.type === "javascript") {
            this.fail(entry.text);
        }
    }

    // Keeps the first failure of the check.
    fail(text) {
        if (text && !this.failure) {
            this.failure = text;
        }
    }

    step(name, reached) {
        this.steps.push({ name, reached });
        return reached;
    }

    navigate(url) {
        return this.send("browsingContext.navigate", { context: this.context, url, wait: "complete" });
    }

    setViewport(width, height, devicePixelRatio) {
        return this.send("browsingContext.setViewport", { context: this.context, viewport: { width, height }, devicePixelRatio });
    }

    // Runs the expression in the page and answers its value, which the expression hands over as JSON text.
    async evaluate(expression) {
        const answer = await this.send("script.evaluate", { expression: `JSON.stringify(${expression})`, target: { context: this.context }, awaitPromise: true, resultOwnership: "none" });
        const value = answer.result?.value;
        return typeof value === "string" ? JSON.parse(value) : null;
    }

    // Waits until the expression answers a value that is not null within the seconds, and answers that value, or null once the seconds passed.
    async waitFor(expression, seconds) {
        const deadline = Date.now() + seconds * 1000;
        while (Date.now() < deadline) {
            const value = await this.evaluate(expression);
            if (value !== null) {
                return value;
            }

            await BidiSession.pause(BidiSession.kPollMilliseconds);
        }

        return null;
    }

    // A press and a release of a finger or of the left button of the mouse at a point of the page, which the browser counts as an input of the person, as it counts a tap or a click.
    press(point, pointerType, milliseconds) {
        const actions = [
            { type: "pointerMove", x: Math.round(point.x), y: Math.round(point.y) },
            { type: "pointerDown", button: 0 },
            { type: "pause", duration: milliseconds },
            { type: "pointerUp", button: 0 },
        ];
        return this.send("input.performActions", { context: this.context, actions: [{ type: "pointer", id: pointerType, parameters: { pointerType }, actions }] });
    }

    // The report of the check: the steps it reached, the warnings and the first failure of the page, the command that the browser did not answer, and every line of its log.
    report() {
        return { steps: this.steps, warnings: this.warnings, failure: this.failure, stalled: this.stalled, log: this.log };
    }

    static print(report) {
        DriverReport.print(report);
    }
}
