// Opens the page of the clipboard check in a headless Chrome that starts a write of the clipboard only inside the handler of an input of the person, as Safari does, then presses the copy button of the app and the one of the error screen and prints what happened as JSON. The app writes the clipboard once on its own as it starts, which the browser must refuse, and once more when its button of the UI takes the press, which must reach the clipboard. Last, a button stops the app with an error, and the report of its error screen must reach the clipboard once the press of its copy button ends and not before, since a browser counts the lift of a finger as an input of the person and never its touch. The page reserves a write at each input, which the write of the app resolves. The page address may name the Worker mode with `hosting=worker`, whose page resolves the reservation once the worker asks. With "touch" the browser emulates a tablet with a touch screen and a finger taps the button, and with "mouse" a desktop window whose mouse clicks it.
// Run it with Node: `node clipboard-check.mjs <debugging port> <page address> <touch|mouse>`.
import { statSync } from "node:fs";
import { basename } from "node:path";
import { fileURLToPath } from "node:url";
import { DevtoolsSession } from "./support/devtools-session.mjs";

class ClipboardCheck {
    // The page of a desktop, in CSS pixels.
    static kDesktop = { width: 1280, height: 800 };

    // The box of the canvas in the page, which the place of the button that the app tells is a share of.
    static kCanvas = "(() => { const box = Module.canvas.getBoundingClientRect(); return { left: box.left, top: box.top, width: box.width, height: box.height }; })()";
    // The line of the app that tells where the middle of the button lies, as shares of the width and the height of the canvas.
    static kPlace = /The button "copy" lies at ([0-9.]+) and ([0-9.]+) of the canvas\./;
    // The browser starts a write of the clipboard only inside the handler of an input of the person, as Safari does, which is stricter than the active input that Chromium and Firefox ask for. A message of the worker is an event of the browser too, so only an event of the interface, such as a pointer or a key, counts as an input.
    static kWatch = `{
            window.clipboardRefused = false;
            const isInput = () => window.event instanceof UIEvent && window.event.isTrusted;
            const refuse = () => Promise.reject(new DOMException("The browser wants to be inside the handler of an input of the person.", "NotAllowedError"));
            const write = Clipboard.prototype.write;
            const writeText = Clipboard.prototype.writeText;
            Clipboard.prototype.write = function (items) {
                return isInput() && !window.clipboardRefused ? write.call(this, items) : refuse();
            };
            Clipboard.prototype.writeText = function (text) {
                return isInput() ? writeText.call(this, text) : refuse();
            };
        }`;
    // How long the browser takes at most to report a promise that nothing heard, or to write what a press that still lasts wrongly asked for.
    static kReportMilliseconds = 500;
    static kCopied = "Copied by the button of the app.";
    // The error that the button "Stop the app" raises, which the report of the error screen holds.
    static kStopped = "The clipboard check stops the app.";
    // How long the check looks for a button of the error screen, or for its report on the clipboard, at most.
    static kSettleMilliseconds = 10000;
    static kPollMilliseconds = 100;
    // The pause between the press and the release of a tap or a click, longer than a frame.
    static kPressMilliseconds = 60;

    constructor(session, touch) {
        this.session = session;
        this.touch = touch;
    }

    clipboard() {
        return this.session.evaluate("navigator.clipboard.readText()", { awaitPromise: true });
    }

    // The point of the page at the middle of the button, from the line of the app that tells its place.
    async findButton() {
        const line = this.session.log.find((each) => ClipboardCheck.kPlace.test(each));
        const match = ClipboardCheck.kPlace.exec(line ?? "");
        if (!match) {
            return null;
        }

        const canvas = await this.session.evaluate(ClipboardCheck.kCanvas);
        return { x: canvas.left + Number(match[1]) * canvas.width, y: canvas.top + Number(match[2]) * canvas.height };
    }

    // The middle of the button of the label in the mirror of the UI for screen readers, which places an element over each button of the app and of its error screen, or null when none came within the bound.
    async findMirrored(label) {
        const find = `(() => { const button = [...document.querySelectorAll("#haylen-accessibility [role='button']")].find((each) => each.getAttribute("aria-label") === "${label}"); if (button === undefined) { return null; } const box = button.getBoundingClientRect(); return { x: box.left + box.width / 2, y: box.top + box.height / 2 }; })()`;
        const deadline = Date.now() + ClipboardCheck.kSettleMilliseconds;
        let point = await this.session.evaluate(find);
        while (!point && Date.now() < deadline) {
            await DevtoolsSession.pause(ClipboardCheck.kPollMilliseconds);
            point = await this.session.evaluate(find);
        }

        return point ?? null;
    }

    async pressDown(point) {
        if (this.touch) {
            await this.session.send("Input.dispatchTouchEvent", { type: "touchStart", touchPoints: [{ x: point.x, y: point.y, id: 1 }] });
            return;
        }

        await this.session.send("Input.dispatchMouseEvent", { type: "mouseMoved", x: point.x, y: point.y, button: "none" });
        await this.session.send("Input.dispatchMouseEvent", { type: "mousePressed", x: point.x, y: point.y, button: "left", clickCount: 1 });
    }

    async lift(point) {
        if (this.touch) {
            await this.session.send("Input.dispatchTouchEvent", { type: "touchEnd", touchPoints: [] });
            return;
        }

        await this.session.send("Input.dispatchMouseEvent", { type: "mouseReleased", x: point.x, y: point.y, button: "left", clickCount: 1 });
    }

    // Drops two files of the repository on the canvas at a quarter of its width and height, as a person who drags them from the system does, which the app must read with their names, their sizes and the point.
    async dropFiles() {
        const files = ["./clipboard-check.mjs", "./support/devtools-session.mjs"].map((file) => fileURLToPath(new URL(file, import.meta.url)));
        const since = this.session.log.length;
        for (const type of ["dragEnter", "dragOver", "drop"]) {
            await this.session.send("Input.dispatchDragEvent", { type, x: ClipboardCheck.kDesktop.width / 4, y: ClipboardCheck.kDesktop.height / 4, data: { items: [], files, dragOperationsMask: 1 } });
        }

        const told = files.map((file) => `"${basename(file)}" of ${statSync(file).size} bytes`).join(" and ");
        return this.session.stepOnLine("took the dropped files", `The drop of ${told} fell at 0.2500 and 0.2500 of the canvas.`, { since });
    }

    async press(point) {
        await this.pressDown(point);
        await DevtoolsSession.pause(ClipboardCheck.kPressMilliseconds);
        await this.lift(point);
    }

    // A read of the clipboard that the browser refuses answers nothing, which holds no report.
    async holdsReport() {
        return ((await this.clipboard()) ?? "").includes(ClipboardCheck.kStopped);
    }

    // The error that stops the app is the one error of the log that this part expects.
    async followErrorScreen() {
        const session = this.session;
        session.failsOn = (entry) => (entry.type === "error" && !entry.text.includes(ClipboardCheck.kStopped) ? entry.text : null);
        await session.evaluate("window.clipboardRefused = false");
        const stop = await this.findMirrored("Stop the app");
        if (stop !== null) {
            await this.press(stop);
        }

        const copy = stop === null ? null : await this.findMirrored("Copy report");
        if (!session.step("stopped", copy !== null)) {
            return;
        }

        await this.pressDown(copy);
        await DevtoolsSession.pause(ClipboardCheck.kReportMilliseconds);
        session.step("kept the report off until the press ends", !(await this.holdsReport()));
        await this.lift(copy);
        const deadline = Date.now() + ClipboardCheck.kSettleMilliseconds;
        while (!(await this.holdsReport()) && Date.now() < deadline) {
            await DevtoolsSession.pause(ClipboardCheck.kPollMilliseconds);
        }

        session.step(this.touch ? "copied the report by a tap" : "copied the report by a click", await this.holdsReport());
    }

    async follow() {
        const session = this.session;
        if (!(await session.stepOnLine("ready", "The clipboard check is ready.", { seconds: 60, since: 0 }))) {
            return;
        }

        const refused = await session.waitForLine('The write of "start" failed with "denied"', { since: 0 });
        if (!session.step("refused without an input of the person", refused && (await this.clipboard()) !== "Written without an input of the person.")) {
            return;
        }

        const button = await this.findButton();
        if (!session.step("found the button", button !== null)) {
            return;
        }

        if (!this.touch && !(await this.dropFiles())) {
            return;
        }

        const since = session.log.length;
        await this.press(button);
        const written = await session.waitForLine('The write of "button" reached the clipboard.', { since });
        if (!session.step(this.touch ? "copied by a tap" : "copied by a click", written && (await this.clipboard()) === ClipboardCheck.kCopied)) {
            return;
        }

        // A browser that refuses every write never reads the text of a reservation, which the next key ends, and the page must report no error for it.
        await session.evaluate("window.clipboardRefused = true");
        for (const code of ["KeyQ", "KeyW"]) {
            const key = { code, key: code.slice(-1).toLowerCase(), windowsVirtualKeyCode: code.charCodeAt(3) };
            await session.send("Input.dispatchKeyEvent", { type: "keyDown", ...key });
            await session.send("Input.dispatchKeyEvent", { type: "keyUp", ...key });
        }

        await DevtoolsSession.pause(ClipboardCheck.kReportMilliseconds);
        session.step("pressed keys while the browser refuses", session.failure === null && (await this.clipboard()) === ClipboardCheck.kCopied);
        await this.followErrorScreen();
    }

    static async run([port, url, mode]) {
        const session = await DevtoolsSession.attach(port);
        const touch = mode === "touch";
        // The page takes the focus, as the window that a person copies from has it, and may read the clipboard, which the check reads back.
        await session.send("Page.bringToFront");
        await session.send("Emulation.setFocusEmulationEnabled", { enabled: true });
        await session.send("Browser.grantPermissions", { origin: new URL(url).origin, permissions: ["clipboardReadWrite", "clipboardSanitizedWrite"] }, null);
        if (touch) {
            await session.send("Emulation.setTouchEmulationEnabled", { enabled: true, maxTouchPoints: 5 });
            await session.send("Emulation.setDeviceMetricsOverride", { width: 1024, height: 768, deviceScaleFactor: 2, mobile: true, screenOrientation: { type: "landscapePrimary", angle: 90 } });
        } else {
            await session.send("Emulation.setDeviceMetricsOverride", { ...ClipboardCheck.kDesktop, deviceScaleFactor: 2, mobile: false });
        }

        await session.addScript(ClipboardCheck.kWatch);
        await session.navigate(url);
        await new ClipboardCheck(session, touch).follow();
        DevtoolsSession.print(session.report());
    }
}

await ClipboardCheck.run(process.argv.slice(2));
