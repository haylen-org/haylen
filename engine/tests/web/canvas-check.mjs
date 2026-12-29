// Opens the page of the canvas check in a headless browser over its debugging protocol as a desktop window of density 2, resizes the page and moves it to a screen of density 1, then prints what happened as JSON. The canvas must fill the page each time, with a framebuffer of the pixels of the page, which the app logs. With "first" the page draws through the first graphics API that starts, with "fallback" the browser offers no WebGPU adapter, so the window of WebGPU closes and the window of WebGL2 opens on the same canvas, with "worker" the page runs the app in the Worker mode, whose canvas the worker draws into, and with "noGraphics" the browser offers no WebGPU adapter and no WebGL2 context on the canvas of the app, so the splash of the page must show that no graphics API started.
// Run it with Node: `node canvas-check.mjs <debugging port> <page address> <first|fallback|worker|noGraphics|fractional>`.
import { DevtoolsSession } from "./support/devtools-session.mjs";

class CanvasCheck {
    // The reason that the runtime logs and the page reports when no graphics API starts, which a page that offers none must give and which is no failure of that page.
    static kNoGraphicsReason = "No graphics API could start on this device";
    // The debugging protocol changes the density of the page without the change of its resolution that a browser reports when a window moves to another screen, so the page keeps the media queries of the resolution that it makes, and the check reports that change to them itself once it changed the density.
    static kResolutions = "const pageMatchMedia = window.matchMedia.bind(window); window.haylenResolutionQueries = []; window.matchMedia = (text) => { const list = pageMatchMedia(text); if (text.includes('resolution')) { window.haylenResolutionQueries.push(list); } return list; };";
    // The pixels of the screen under the canvas as the browser counts them, once the page laid the canvas out again.
    static kExactPixels = `new Promise((resolve) => {
        const observer = new ResizeObserver((entries) => {
            const [size] = entries.at(-1).devicePixelContentBoxSize;
            observer.disconnect();
            resolve([size.inlineSize, size.blockSize]);
        });
        observer.observe(document.getElementById("canvas"), { box: "device-pixel-content-box" });
    })`;
    // Windows whose canvas ends inside a CSS pixel on a screen of such a density, or whose pixels round another way from whole points than from the box.
    static kFractionalWindows = [[803, 707], [806, 711], [811, 723], [905, 634], [907, 641], [1001, 777]];
    static kNoAdapter = "if (window.GPU) { GPU.prototype.requestAdapter = async () => null; }";
    // The loader of the page finds WebGL2 on a canvas of its own, so the page starts the runtime, whose canvas then gives no context, as a driver that refuses the attributes of the app does.
    static kNoWebGl = "const pageGetContext = HTMLCanvasElement.prototype.getContext; HTMLCanvasElement.prototype.getContext = function (type, ...options) { return type === 'webgl2' && this.id === 'canvas' ? null : pageGetContext.call(this, type, ...options); };";
    static kCanvas = '(() => { const canvas = document.getElementById("canvas"); const box = canvas.getBoundingClientRect(); return { width: box.width, height: box.height, pixelWidth: canvas.width, pixelHeight: canvas.height }; })()';
    static kSplash = 'JSON.stringify({ failed: document.getElementById("splash")?.classList.contains("failed") ?? false, details: document.getElementById("splash-details")?.textContent ?? "" })';

    constructor(session, mode) {
        this.session = session;
        this.mode = mode;
    }

    // A desktop window without touch, whose size the check changes.
    size(width, height, density) {
        return this.session.send("Emulation.setDeviceMetricsOverride", { width, height, deviceScaleFactor: density, mobile: false });
    }

    async moveToScreen(width, height, density) {
        await this.size(width, height, density);
        await this.session.evaluate('for (const list of window.haylenResolutionQueries.splice(0)) { list.dispatchEvent(new Event("change")); }');
    }

    // Waits until the canvas covers the whole page with a drawable of every pixel of the page and the app logs that framebuffer, and records whether that happened within the seconds, with what the canvas showed otherwise. In the Worker mode the page hands the drawable of its canvas to the worker, so there the framebuffer that the app logs tells the pixels.
    async fills(name, width, height, density, since, seconds = 10) {
        const session = this.session;
        const pixelWidth = width * density;
        const pixelHeight = height * density;
        const logged = await session.waitForLine(`The canvas check draws ${pixelWidth} by ${pixelHeight} pixels.`, { since, seconds });
        const deadline = Date.now() + seconds * 1000;
        let shown = await session.evaluate(CanvasCheck.kCanvas);
        const drawn = () => this.mode === "worker" || (shown.pixelWidth === pixelWidth && shown.pixelHeight === pixelHeight);
        const filled = () => shown.width === width && shown.height === height && drawn();
        while (Date.now() < deadline && !filled()) {
            await DevtoolsSession.pause(200);
            shown = await session.evaluate(CanvasCheck.kCanvas);
        }

        session.step(name, logged && filled());
        if (!filled()) {
            session.log.push(`The canvas showed ${shown.width} by ${shown.height} points with ${shown.pixelWidth} by ${shown.pixelHeight} pixels on a page of ${width} by ${height} points at density ${density}.`);
        }
    }

    // On a screen of a density that is no whole number, which only a browser started for it has, the drawable must hold each pixel of the screen under the canvas, or the browser stretches the picture.
    async followFractionalDensity() {
        const session = this.session;
        const { windowId } = await session.send("Browser.getWindowForTarget", { targetId: session.pageTarget }, null);
        for (const [width, height] of CanvasCheck.kFractionalWindows) {
            const since = session.log.length;
            await session.send("Browser.setWindowBounds", { windowId, bounds: { width, height } }, null);
            await DevtoolsSession.pause(500);
            const [pixelWidth, pixelHeight] = await session.evaluate(CanvasCheck.kExactPixels, { awaitPromise: true, seconds: 5 });
            const logged = await session.waitForLine(`The canvas check draws ${pixelWidth} by ${pixelHeight} pixels.`, { since, seconds: 10 });
            const shown = await session.evaluate(CanvasCheck.kCanvas);
            session.step(`draws every pixel of a window of ${width} by ${height}`, logged && shown.pixelWidth === pixelWidth && shown.pixelHeight === pixelHeight);
        }
    }

    // The splash of the page shows the failure of a start that never reached the app, with the reason that the runtime reported.
    async showsFailure(text, seconds) {
        const deadline = Date.now() + seconds * 1000;
        while (Date.now() < deadline) {
            const state = JSON.parse((await this.session.evaluate(CanvasCheck.kSplash)) ?? "{}");
            if (state.failed && state.details.includes(text)) {
                return true;
            }

            await DevtoolsSession.pause(250);
        }

        return false;
    }

    async follow() {
        const session = this.session;
        if (this.mode === "noGraphics") {
            session.step("showed the failure", await this.showsFailure(CanvasCheck.kNoGraphicsReason, 60));
            return;
        }

        if (!(await session.stepOnLine("ready", "The canvas check is ready", { seconds: 60, since: 0 }))) {
            return;
        }

        if (this.mode === "fallback") {
            await session.stepOnLine("fell back to WebGL2", 'The app draws through "webGl2"', { since: 0 });
        }

        if (this.mode === "fractional") {
            await this.followFractionalDensity();
            return;
        }

        await this.fills("fills the page", 1440, 900, 2, 0);
        let since = session.log.length;
        await this.size(1200, 760, 2);
        await this.fills("follows a resize", 1200, 760, 2, since);
        since = session.log.length;
        await this.moveToScreen(1200, 760, 1);
        await this.fills("follows the density", 1200, 760, 1, since);
    }

    static async run([port, url, mode]) {
        const session = await DevtoolsSession.attach(port);
        session.failsOn = (entry) => (entry.type === "error" && !(mode === "noGraphics" && entry.text.includes(CanvasCheck.kNoGraphicsReason)) ? entry.text : null);
        const check = new CanvasCheck(session, mode);
        if (mode !== "fractional") {
            await check.size(1440, 900, 2);
        }
        await session.addScript(CanvasCheck.kResolutions);
        if (mode === "fallback" || mode === "noGraphics") {
            await session.addScript(CanvasCheck.kNoAdapter);
        }

        if (mode === "noGraphics") {
            await session.addScript(CanvasCheck.kNoWebGl);
        }

        await session.navigate(url);
        await check.follow();
        DevtoolsSession.print(session.report());
    }
}

await CanvasCheck.run(process.argv.slice(2));
