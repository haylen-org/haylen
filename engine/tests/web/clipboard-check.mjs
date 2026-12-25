// Opens the page of the clipboard check in a headless Chrome that starts a write of the clipboard only inside the handler of an input of the person, as Safari does, then presses the copy button of the app and prints what happened as JSON. The app writes the clipboard once on its own as it starts, which the browser must refuse, and once more when its button of the UI takes the press, which must reach the clipboard. The page reserves a write at each input, which the write of the app resolves. The page address may name the Worker mode with `hosting=worker`, whose page resolves the reservation once the worker asks. With "touch" the browser emulates a tablet with a touch screen and a finger taps the button, and with "mouse" a desktop window whose mouse clicks it.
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
    // How long the browser takes at most to report a promise that nothing heard.
    static kReportMilliseconds = 500;
    static kCopied = "Copied by the button of the app.";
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

    async press(point) {
        if (this.touch) {
            await this.session.send("Input.dispatchTouchEvent", { type: "touchStart", touchPoints: [{ x: point.x, y: point.y, id: 1 }] });
            await DevtoolsSession.pause(ClipboardCheck.kPressMilliseconds);
            await this.session.send("Input.dispatchTouchEvent", { type: "touchEnd", touchPoints: [] });
            return;
        }

        await this.session.send("Input.dispatchMouseEvent", { type: "mouseMoved", x: point.x, y: point.y, button: "none" });
        await this.session.send("Input.dispatchMouseEvent", { type: "mousePressed", x: point.x, y: point.y, button: "left", clickCount: 1 });
        await DevtoolsSession.pause(ClipboardCheck.kPressMilliseconds);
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
