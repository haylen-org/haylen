// Opens the page of the error screen check in a headless browser over its debugging protocol, stops the app with an error, copies the report of the error screen and restarts the app from it, then prints what happened as JSON. The page address names the graphics API with `?graphicsApi=`, which the app must draw through, since a restart makes a new GPU device. With "granted" the browser lets the page write the clipboard, and the check expects the app drawn on after the page draws into a canvas of its own, the report on the clipboard, and the app drawn again after the key R and after a click on the restart button. With "refused" the browser refuses every write and with "missing" it has no clipboard API, and the check expects a warning in the log of the page, an untouched clipboard and the app drawn again after the key R. With "unknownApi" the address names a graphics API that the engine does not know, and the check expects its reason in the log of the page and in the failure that the page shows, and no exception.
// Run it with Node: `node error-screen-check.mjs <debugging port> <page address> <granted|refused|missing|unknownApi>`.
import { inflateSync } from "node:zlib";
import { DevtoolsSession } from "./support/devtools-session.mjs";

class ErrorScreenCheck {
    static kWidth = 960;
    static kHeight = 540;
    static kErrorBackground = [0x16, 0x19, 0x25];
    static kButtonColor = [0x2e, 0x34, 0x47];
    static kMagenta = [255, 0, 255];
    static kReady = "The error screen check is ready.";
    // The other modes refuse every write of the clipboard or take its API away.
    static kWatch = {
        granted: "",
        refused: `Clipboard.prototype.writeText = function () {
                return Promise.reject(new DOMException("The browser refused the clipboard.", "NotAllowedError"));
            };`,
        missing: "delete Navigator.prototype.clipboard;",
        unknownApi: "",
    };

    constructor(session, mode, api) {
        this.session = session;
        this.mode = mode;
        this.api = api;
    }

    async click(x, y) {
        for (const type of ["mouseMoved", "mousePressed", "mouseReleased"]) {
            await this.session.send("Input.dispatchMouseEvent", { type, x, y, button: type === "mouseMoved" ? "none" : "left", clickCount: 1 });
            await DevtoolsSession.pause(100);
        }
    }

    // Decodes the screenshot of the page here, never in the page, whose canvas of its own would share the GPU of the browser with the app it checks, and returns its pixels as RGB values. The screenshot is an 8-bit PNG with or without alpha, whose rows each start with their filter.
    async capture() {
        const { data } = await this.session.send("Page.captureScreenshot", { format: "png" });
        return ErrorScreenCheck.decode(Buffer.from(data, "base64"));
    }

    static decode(file) {
        const width = ErrorScreenCheck.kWidth;
        const height = ErrorScreenCheck.kHeight;
        const chunks = [];
        let channels = 4;
        for (let offset = 8; offset < file.length; ) {
            const length = file.readUInt32BE(offset);
            const type = file.toString("latin1", offset + 4, offset + 8);
            const body = file.subarray(offset + 8, offset + 8 + length);
            if (type === "IHDR") {
                channels = body[9] === 6 ? 4 : 3;
            } else if (type === "IDAT") {
                chunks.push(body);
            }

            offset += length + 12;
        }

        const filtered = inflateSync(Buffer.concat(chunks));
        const stride = width * channels;
        const pixels = Buffer.alloc(stride * height);
        for (let row = 0; row < height; row += 1) {
            const filter = filtered[row * (stride + 1)];
            for (let index = 0; index < stride; index += 1) {
                const value = filtered[row * (stride + 1) + 1 + index];
                const left = index >= channels ? pixels[row * stride + index - channels] : 0;
                const up = row > 0 ? pixels[(row - 1) * stride + index] : 0;
                const corner = row > 0 && index >= channels ? pixels[(row - 1) * stride + index - channels] : 0;
                const guess = left + up - corner;
                const nearest = Math.abs(guess - left) <= Math.abs(guess - up) && Math.abs(guess - left) <= Math.abs(guess - corner) ? left : Math.abs(guess - up) <= Math.abs(guess - corner) ? up : corner;
                const predicted = [0, left, up, (left + up) >> 1, nearest][filter];
                pixels[row * stride + index] = (value + predicted) & 0xff;
            }
        }

        return (x, y) => [...pixels.subarray((y * width + x) * channels, (y * width + x) * channels + 3)];
    }

    static near(pixel, color) {
        return pixel.every((value, index) => Math.abs(value - color[index]) <= 4);
    }

    // The canvas shows a color once the frames drew it, which the check waits for over a few seconds. The top right corner shows the background of the app and of the error screen alike.
    async shows(color) {
        for (let attempt = 0; attempt < 20; attempt += 1) {
            const pixel = await this.capture();
            if (ErrorScreenCheck.near(pixel(ErrorScreenCheck.kWidth - 4, 4), color)) {
                return true;
            }

            await DevtoolsSession.pause(250);
        }

        return false;
    }

    // The buttons of the error screen lie along its bottom edge, so the restart button is the second run of their color along a row just below their top edge.
    async findRestartButton() {
        const pixel = await this.capture();
        const color = ErrorScreenCheck.kButtonColor;
        const near = ErrorScreenCheck.near;
        let bottom = ErrorScreenCheck.kHeight - 1;
        while (bottom > 0 && !near(pixel(30, bottom), color)) {
            bottom -= 1;
        }

        let top = bottom;
        while (top > 0 && near(pixel(30, top - 1), color)) {
            top -= 1;
        }

        const runs = [];
        for (let x = 0; x < ErrorScreenCheck.kWidth; x += 1) {
            if (!near(pixel(x, top + 1), color)) {
                continue;
            }

            if (runs.length > 0 && runs.at(-1).end === x - 1) {
                runs.at(-1).end = x;
            } else {
                runs.push({ start: x, end: x });
            }
        }

        const button = runs.filter((run) => run.end - run.start > 20)[1];
        return button ? { x: (button.start + button.end) / 2, y: (top + bottom) / 2 } : null;
    }

    // A page that draws into a canvas of its own, as this one that decodes a screenshot of itself does, may make the browser take the GPU away from the app, as headless Chrome on Linux with SwiftShader does. The app then starts again on the one replacement of its device and draws on.
    async drawsOn(name) {
        const session = this.session;
        const since = session.log.length;
        const { data } = await session.send("Page.captureScreenshot", { format: "png" });
        await session.evaluate(`(async () => {
            const image = await createImageBitmap(await (await fetch("data:image/png;base64,${data}")).blob());
            const canvas = new OffscreenCanvas(image.width, image.height);
            const context = canvas.getContext("2d");
            context.drawImage(image, 0, 0);
            return context.getImageData(0, 0, 1, 1).data.length;
        })()`, { awaitPromise: true });
        const lost = await session.waitForLine("stopped working", { seconds: 3, since });
        const started = !lost || (await session.waitForLine(ErrorScreenCheck.kReady, { since }));
        const failed = session.log.slice(since).some((line) => line.includes("cannot draw"));
        return session.step(name, started && (await this.shows(ErrorScreenCheck.kMagenta)) && !failed);
    }

    clipboard() {
        return this.session.evaluate("navigator.clipboard ? navigator.clipboard.readText() : ''", { awaitPromise: true });
    }

    // The app stops once E is pressed, and the error screen replaces its magenta.
    async stop(name) {
        const since = this.session.log.length;
        await this.session.pressKey("e", "KeyE", 69);
        return this.session.step(name, (await this.session.waitForLine("The error screen check stops the app.", { since })) && (await this.shows(ErrorScreenCheck.kErrorBackground)));
    }

    async restart(name, action) {
        const since = this.session.log.length;
        await action();
        return this.session.step(name, (await this.session.waitForLine(ErrorScreenCheck.kReady, { since })) && (await this.shows(ErrorScreenCheck.kMagenta)));
    }

    pressR() {
        return this.session.pressKey("r", "KeyR", 82);
    }

    // A page that names a graphics API the engine does not know never starts the app, and the reason reaches the log and the page, over the splash or on the error screen, with no exception of its own. The loader shows the reason over its splash when the error comes before the start, and the error screen of the engine shows it on the canvas once the splash ends.
    async followUnknownApi() {
        const session = this.session;
        const reason = `The graphics API "${this.api}" of "--graphics-api" is unknown.`;
        session.step("reported", await session.waitForLine(reason, { seconds: 60, since: 0 }));
        session.step("shown", (await session.evaluate("document.body.innerText")).includes(reason) || (await this.shows(ErrorScreenCheck.kErrorBackground)));
    }

    async followGranted() {
        const session = this.session;
        await session.pressKey("c", "KeyC", 67);
        await DevtoolsSession.pause(500);
        const copied = await this.clipboard();
        session.step("copied", copied.startsWith("The app stopped with an error") && copied.includes("The error screen check stops the app."));
        if ((await this.restart("restarted by the key", () => this.pressR())) && (await this.stop("stopped again"))) {
            const button = await this.findRestartButton();
            await this.restart("restarted by a click", () => (button ? this.click(button.x, button.y) : DevtoolsSession.pause(0)));
        }
    }

    async followRefused() {
        const session = this.session;
        const since = session.log.length;
        await session.pressKey("c", "KeyC", 67);
        const warned = await session.waitForLine(this.mode === "refused" ? "The browser refused to write the clipboard" : "The page cannot write the clipboard", { since });
        session.step("refused", warned && !(await this.clipboard()).includes("The error screen check stops the app."));
        await this.restart("restarted by the key", () => this.pressR());
    }

    async follow() {
        const session = this.session;
        if (this.mode === "unknownApi") {
            await this.followUnknownApi();
            return;
        }

        const ready = (await session.waitForLine(ErrorScreenCheck.kReady, { seconds: 60, since: 0 })) && (await session.waitForLine(`The app draws through "${this.api}".`, { since: 0 }));
        if (!session.step("ready", ready && (await this.shows(ErrorScreenCheck.kMagenta)))) {
            return;
        }

        if (this.mode === "granted" && !(await this.drawsOn("drew on after a canvas of the page"))) {
            return;
        }

        if (!(await this.stop("stopped"))) {
            return;
        }

        if (this.mode === "granted") {
            await this.followGranted();
        } else {
            await this.followRefused();
        }
    }

    static async run([port, url, mode]) {
        const session = await DevtoolsSession.attach(port);
        // Only exceptions of the page fail this check, since the error screen logs the error that stops the app.
        session.failsOn = () => null;
        await session.send("Browser.grantPermissions", { origin: new URL(url).origin, permissions: ["clipboardReadWrite", "clipboardSanitizedWrite"] }, null);
        await session.send("Emulation.setDeviceMetricsOverride", { width: ErrorScreenCheck.kWidth, height: ErrorScreenCheck.kHeight, deviceScaleFactor: 1, mobile: false });
        await session.send("Emulation.setFocusEmulationEnabled", { enabled: true });
        await session.addScript(ErrorScreenCheck.kWatch[mode]);
        await session.navigate(url);
        const check = new ErrorScreenCheck(session, mode, new URL(url).searchParams.get("graphicsApi"));
        await check.follow();
        DevtoolsSession.print(session.report());
    }
}

await ErrorScreenCheck.run(process.argv.slice(2));
