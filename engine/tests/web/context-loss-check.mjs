// Opens the page of the context loss check in a headless browser over its debugging protocol, makes the browser lose the WebGL2 context of the canvas of the app through the extension "WEBGL_lose_context" and restore it, then prints what happened as JSON. The app clears to magenta, shows a green circle that it draws into a render target once, fills a corner with a blue texture that it makes from pixels and draws a red box of 3D under a sun in another corner, and the check expects the app to wait while the context is lost, to go on with its state once the browser restored the context, without a new start, and to draw the four on the new device. With "page" the module runs on the page, with "worker" in the dedicated worker of the Worker mode, whose `OffscreenCanvas` holds the context, and with "background" the page hides while the browser loses and restores the context, so no frame of the app runs in between, and the app must go on once the page shows. The modes "gone", "goneWorker" and "nothing" start on WebGPU, destroy its device and let the browser give no other one. With "gone" and "goneWorker" the app must hear it before it starts again on WebGL2, find what it saved then and draw the four in the canvas that took the place of the one before, on the page and in the Worker mode, and with "nothing" the browser gives no WebGL2 either, so the splash must come back with the reason and its button.
// Run it with Node: `node context-loss-check.mjs <debugging port> <page address> <page|worker|background|gone|goneWorker|nothing>`.
import { DevtoolsSession } from "./support/devtools-session.mjs";
import { Screenshot } from "./support/screenshot.mjs";

class ContextLossCheck {
    static kWidth = 960;
    static kHeight = 540;
    static kMagenta = [255, 0, 255];
    static kGreen = [0, 255, 0];
    static kBlue = [0, 0, 255];
    // The software renderer compiles the shaders of 3D within this time, once as the page starts and again on the restored context.
    static kDrawSeconds = 60;
    static kReady = "The context loss check is ready.";
    static kWaiting = "so the app goes on once the context comes back.";
    static kRestored = "The app goes on: render target empty true, texture empty false.";
    // The device that finds its context lost says so as an error, which this check expects.
    static kLost = "was lost, so the device stops drawing.";
    static kLostWebGpu = "The WebGPU device was lost: ";
    static kChanged = "The app starts again on webGl2.";
    static kCameBack = "The app found its place on webGl2.";
    // The engine ends the app with its reason once no graphics API starts, and the splash tells the person.
    static kNoGraphics = "No graphics API could start on this device";
    static kGivesUp = "The graphics of this page stopped and did not start again.";
    // The device of the app makes a command encoder in its next frame, which hands the check the device to destroy, once the browser gives no adapter any more.
    static kDestroy = `new Promise((resolve) => {
        const make = GPUDevice.prototype.createCommandEncoder;
        GPU.prototype.requestAdapter = async () => null;
        GPUDevice.prototype.createCommandEncoder = function (...values) {
            GPUDevice.prototype.createCommandEncoder = make;
            setTimeout(() => {
                this.destroy();
                resolve(true);
            });
            return make.apply(this, values);
        };
    })`;
    static kRefuseCanvas = "HTMLCanvasElement.prototype.getContext = () => null";
    // Answers whether the splash with its button faded in again over the app within its bound.
    static kFailed = `new Promise((resolve) => {
        const end = performance.now() + 10000;
        const look = () => {
            const shown = document.getElementById("splash").checkVisibility({ opacityProperty: true, visibilityProperty: true }) && document.getElementById("splash-retry").checkVisibility();
            return shown || performance.now() > end ? resolve(shown) : setTimeout(look, 20);
        };
        look();
    })`;
    // The extension stays with the canvas for the restore, since a lost context answers no extension.
    static kLose = `(async () => {
        const canvas = Module.canvas;
        const context = canvas.getContext("webgl2");
        self.haylenLoseContext = context.getExtension("WEBGL_lose_context");
        const lost = new Promise((resolve) => canvas.addEventListener("webglcontextlost", resolve, { once: true }));
        self.haylenLoseContext.loseContext();
        await lost;
        return context.isContextLost();
    })()`;
    // A browser restores the context only when the page prevented the default of the loss, and refuses "restoreContext" otherwise.
    static kRestore = `(async () => {
        const canvas = Module.canvas;
        const restored = new Promise((resolve) => canvas.addEventListener("webglcontextrestored", () => resolve(true), { once: true }));
        self.haylenLoseContext.restoreContext();
        return Promise.race([restored, new Promise((resolve) => setTimeout(() => resolve(false), 5000))]);
    })()`;
    static kHoldsCanvas = 'typeof Module === "object" && typeof OffscreenCanvas === "function" && Module.canvas instanceof OffscreenCanvas';
    // The browser reports a call that WebGL refuses, such as the delete of an object that the context held before its loss, in its log rather than in the console of the page.
    static kRefusedCall = /WebGL.*INVALID/;

    constructor(session, mode) {
        this.session = session;
        this.mode = mode;
        this.target = session.sessionId;
    }

    // The face of the box is red only while the sun lights it, with a trace of the white of its reflection, and black without the light.
    static isLitRed([red, green, blue]) {
        return red > 200 && green < 80 && blue < 80;
    }

    // The app draws its magenta around the green circle, its blue corner and its box once the frames drew them, which the check waits for.
    async draws() {
        const end = Date.now() + ContextLossCheck.kDrawSeconds * 1000;
        while (Date.now() < end) {
            const pixel = await Screenshot.capture(this.session);
            const corner = pixel(ContextLossCheck.kWidth - 4, 4);
            const texture = pixel(4, 4);
            const middle = pixel(ContextLossCheck.kWidth / 2, ContextLossCheck.kHeight / 2);
            const box = pixel(ContextLossCheck.kWidth / 8, Math.floor((ContextLossCheck.kHeight * 7) / 8));
            if (Screenshot.near(corner, ContextLossCheck.kMagenta) && Screenshot.near(texture, ContextLossCheck.kBlue) && Screenshot.near(middle, ContextLossCheck.kGreen) && ContextLossCheck.isLitRed(box)) {
                return true;
            }

            await DevtoolsSession.pause(250);
        }

        return false;
    }

    // In the Worker mode the context belongs to the worker of the runtime, which holds the canvas, while the worker of the content store holds none.
    async findCanvas() {
        if (this.mode !== "worker" && this.mode !== "goneWorker") {
            return true;
        }

        for (const worker of this.session.workers) {
            if (await this.session.evaluate(ContextLossCheck.kHoldsCanvas, { sessionId: worker })) {
                this.target = worker;
                return true;
            }
        }

        return false;
    }

    run(expression) {
        return this.session.evaluate(expression, { awaitPromise: true, sessionId: this.target });
    }

    async followShown() {
        const session = this.session;
        const since = session.log.length;
        const lost = await this.run(ContextLossCheck.kLose);
        if (!session.step("lost the context", lost === true && (await session.waitForLine(ContextLossCheck.kWaiting, { since })))) {
            return;
        }

        // The app goes on only once the browser restored the context, so it hears of no new device while the context stays lost.
        await DevtoolsSession.pause(1000);
        if (!session.step("waited for the browser", !session.log.slice(since).some((line) => line.includes(ContextLossCheck.kRestored)))) {
            return;
        }

        const restoring = session.log.length;
        if (session.step("restored", (await this.run(ContextLossCheck.kRestore)) === true)) {
            await this.followRestored(restoring);
        }
    }

    // The app that goes on keeps its state, so its source never runs a second time.
    async followRestored(since) {
        const session = this.session;
        const heard = await session.waitForLine(ContextLossCheck.kRestored, { since });
        const kept = !session.log.slice(since).some((line) => line.includes(ContextLossCheck.kReady));
        if (session.step("went on", heard && kept)) {
            session.step("drew again", await this.draws());
        }
    }

    // The browser destroys the device of the app and gives no other one, so WebGL2 takes over in a canvas of its own.
    async followGone() {
        const session = this.session;
        const since = session.log.length;
        if (!session.step("lost WebGPU for good", (await this.run(ContextLossCheck.kDestroy)) === true)) {
            return;
        }

        const told = await session.waitForLine(ContextLossCheck.kChanged, { since });
        if (session.step("told the app before it started again", told && (await session.waitForLine(ContextLossCheck.kCameBack, { since, seconds: 60 })))) {
            session.step("drew again", await this.draws());
        }
    }

    async followNothing() {
        const session = this.session;
        const since = session.log.length;
        await session.evaluate(ContextLossCheck.kRefuseCanvas);
        if (session.step("lost WebGPU for good", (await this.run(ContextLossCheck.kDestroy)) === true)) {
            const told = await session.waitForLine(ContextLossCheck.kGivesUp, { since });
            session.step("told why and offered to try again", told && (await session.evaluate(ContextLossCheck.kFailed, { awaitPromise: true, seconds: 15 })));
        }
    }

    // A hidden page runs no frame of the app, so the engine hears of the loss from the page once it shows again, after the browser already restored the context.
    async followBackground() {
        const session = this.session;
        const other = await session.send("Target.createTarget", { url: "about:blank" }, null);
        await session.send("Target.activateTarget", { targetId: other.targetId }, null);
        if (!session.step("hidden", (await session.evaluate("document.visibilityState")) === "hidden")) {
            return;
        }

        const since = session.log.length;
        const lost = await this.run(ContextLossCheck.kLose);
        const restored = await this.run(ContextLossCheck.kRestore);
        if (!session.step("lost and restored in the background", lost === true && restored === true)) {
            return;
        }

        await session.send("Target.activateTarget", { targetId: session.pageTarget }, null);
        await session.send("Page.bringToFront");
        await this.followRestored(since);
    }

    async follow() {
        const session = this.session;
        const api = ["gone", "goneWorker", "nothing"].includes(this.mode) ? "webGpu" : "webGl2";
        const ready = (await session.waitForLine(ContextLossCheck.kReady, { seconds: 60, since: 0 })) && (await session.waitForLine(`The app draws through "${api}".`, { since: 0 }));
        if (!session.step("ready", ready && (await this.findCanvas()) && (await this.draws()))) {
            return;
        }

        if (this.mode === "background") {
            await this.followBackground();
        } else if (this.mode === "nothing") {
            await this.followNothing();
        } else if (this.mode !== "page" && this.mode !== "worker") {
            await this.followGone();
        } else {
            await this.followShown();
        }
    }

    // Fails the check on every call that WebGL refused, on the page and in its workers, since the device must touch none of the objects that the context lost. The log of the page also holds what its workers write to the console, such as the log of the app in the Worker mode, whose source is the worker and never the rendering of the browser.
    static async followRefusedCalls(session) {
        session.listen("Log.entryAdded", ({ entry }) => session.fail(entry.source === "rendering" && ContextLossCheck.kRefusedCall.test(entry.text) ? entry.text : null));
        session.listen("Target.attachedToTarget", (params) => session.send("Log.enable", {}, params.sessionId));
        await session.send("Log.enable");
    }

    static async run([port, url, mode]) {
        const session = await DevtoolsSession.attach(port);
        const expected = [ContextLossCheck.kLost, ContextLossCheck.kLostWebGpu, ...(mode === "nothing" ? [ContextLossCheck.kNoGraphics, ContextLossCheck.kGivesUp] : [])];
        session.failsOn = (entry) => (entry.type === "error" && !expected.some((text) => entry.text.includes(text)) ? entry.text : null);
        await ContextLossCheck.followRefusedCalls(session);
        await session.send("Emulation.setDeviceMetricsOverride", { width: ContextLossCheck.kWidth, height: ContextLossCheck.kHeight, deviceScaleFactor: 1, mobile: false });
        await session.navigate(url);
        const check = new ContextLossCheck(session, mode);
        await check.follow();
        DevtoolsSession.print(session.report());
    }
}

await ContextLossCheck.run(process.argv.slice(2));
