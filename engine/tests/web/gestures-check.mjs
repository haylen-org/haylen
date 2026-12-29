// Opens the page of the gestures check in a headless browser that emulates a tablet with a touch screen, moves fingers over the app through the debugging protocol and follows what the app logs, then prints what happened as JSON. A tap on a button presses it, a drag that starts on a tile of a shelf scrolls the shelf sideways and presses no tile, a slider in the list keeps its finger while it moves across and down, a drag that starts on a button at the top of the list scrolls the list and presses no button, and a finger that holds the touch stick stays with the stick past its circle while a second finger turns the camera of the app, which sees only that second finger. The page address may name the Worker mode with `hosting=worker`.
// Run it with Node: `node gestures-check.mjs <debugging port> <page address>`.
import { DevtoolsSession } from "./support/devtools-session.mjs";

class GesturesCheck {
    // The box of the canvas in the page, which the places of the nodes that the app tells are shares of.
    static kCanvas = "(() => { const box = Module.canvas.getBoundingClientRect(); return { left: box.left, top: box.top, width: box.width, height: box.height }; })()";
    // A line of the app that tells where the middle of a node lies, as shares of the width and the height of the canvas.
    static kPlace = /The node "([^"]+)" lies at ([0-9.]+) and ([0-9.]+) of the canvas\./;
    // The moves of a drag and the pause after each one, longer than a frame, so the app reads the finger in every frame of the drag as a person moves it.
    static kDragSteps = 20;
    static kStepMilliseconds = 20;
    // How long the check waits for the place of the slider at most.
    static kSlideMilliseconds = 10000;
    // How long the page that runs the runtime on itself waits, once for all gestures, for a line that must not come, such as the tap of a button that a drag started on.
    static kQuietMilliseconds = 1500;
    // How far the stick finger slides to the right past the middle of the stick, as a share of the width of the canvas, and where the second finger lands, in the empty part of the screen that the app turns its camera with.
    static kStickSlide = 0.2;
    static kCameraFinger = { x: 0.85, y: 0.35 };

    constructor(session, canvas, places) {
        this.session = session;
        this.canvas = canvas;
        this.places = places;
        // The lines of the log that the drags started at.
        this.shelfStart = 0;
        this.sliderStart = 0;
        this.listStart = 0;
    }

    // The point of the page at the middle of a node, or at a place given as shares of the canvas.
    point(place) {
        const shares = typeof place === "string" ? this.places.get(place) : place;
        return { x: this.canvas.left + shares.x * this.canvas.width, y: this.canvas.top + shares.y * this.canvas.height };
    }

    touch(type, points) {
        return this.session.send("Input.dispatchTouchEvent", { type, touchPoints: points.map((point) => ({ x: point.x, y: point.y, id: point.id })) });
    }

    async tap(place) {
        const at = this.point(place);
        await this.touch("touchStart", [{ ...at, id: 1 }]);
        await DevtoolsSession.pause(GesturesCheck.kStepMilliseconds * 3);
        await this.touch("touchEnd", []);
    }

    // Moves the fingers in steps from where they are by their own offsets in pixels of the page, with every finger that stays down in each move, as the browser wants every active finger in each event.
    async slide(fingers) {
        for (let step = 1; step <= GesturesCheck.kDragSteps; step++) {
            const share = step / GesturesCheck.kDragSteps;
            const points = fingers.map((finger) => ({ id: finger.id, x: finger.x + finger.dx * share, y: finger.y + finger.dy * share }));
            await this.touch("touchMove", points);
            await DevtoolsSession.pause(GesturesCheck.kStepMilliseconds);
        }

        for (const finger of fingers) {
            finger.x += finger.dx;
            finger.y += finger.dy;
            finger.dx = 0;
            finger.dy = 0;
        }
    }

    async drag(place, dx, dy) {
        const finger = { ...this.point(place), id: 1, dx, dy };
        await this.touch("touchStart", [finger]);
        await DevtoolsSession.pause(GesturesCheck.kStepMilliseconds);
        await this.slide([finger]);
        await this.touch("touchEnd", []);
    }

    // Whether every line of `lines` came since the line at `since`.
    async observed(since, lines) {
        const waits = await Promise.all(lines.map((line) => this.session.waitForLine(line, { since })));
        return waits.every(Boolean);
    }

    async tapsAButton() {
        const since = this.session.log.length;
        await this.session.evaluate("window.haylenCanceledTouch = null; window.addEventListener('touchstart', (event) => (window.haylenCanceledTouch = event.defaultPrevented), { once: true });");
        await this.tap("first");
        this.session.step("the page keeps the touch from the gestures of the browser", await this.session.evaluate("window.haylenCanceledTouch"));
        this.session.step("a tap presses the button", await this.observed(since, ['The arena decided "tap" for "first"', 'The button "first" took a tap.']));
    }

    async scrollsTheShelf() {
        this.shelfStart = this.session.log.length;
        await this.drag("tile-2", -200, 0);
        this.session.step("a drag that starts on a tile scrolls the shelf", await this.observed(this.shelfStart, ['The arena decided "scrollHorizontal" for "shelf" by "slop".']));
    }

    async movesTheSlider() {
        this.sliderStart = this.session.log.length;
        await this.drag("volume", 80, 60);
        const kept = await this.observed(this.sliderStart, ['The arena decided "claim" for "volume" by "claimed".']);
        this.session.step("the slider keeps its finger in the list", kept && (await this.slid()));
    }

    // Whether the slider told a place of the last part of the drag, which it does once the app read those moves.
    async slid() {
        const deadline = Date.now() + GesturesCheck.kSlideMilliseconds;
        const told = () => this.session.log.slice(this.sliderStart).some((line) => /The slider moved to (0\.[6-9][0-9]|1\.00)\./.test(line));
        while (!told() && Date.now() < deadline) {
            await DevtoolsSession.pause(GesturesCheck.kStepMilliseconds);
        }

        return told();
    }

    async scrollsTheList() {
        this.listStart = this.session.log.length;
        await this.drag("first", 0, -150);
        this.session.step("a drag that starts on a button scrolls the list", await this.observed(this.listStart, ['The arena decided "scrollVertical" for "list" by "slop".']));
    }

    // The stick finger slides past the circle of the stick and holds there while a second finger lands in the empty part of the screen and travels across, which turns the camera of the app with the stick still leaning all the way and with only the second finger among the fingers of the app.
    async turnsTheCameraBesideTheStick() {
        const since = this.session.log.length;
        const stick = { ...this.point("stick"), id: 1, dx: this.canvas.width * GesturesCheck.kStickSlide, dy: 0 };
        await this.touch("touchStart", [stick]);
        await DevtoolsSession.pause(GesturesCheck.kStepMilliseconds);
        await this.slide([stick]);

        const camera = { ...this.point(GesturesCheck.kCameraFinger), id: 2, dx: -150, dy: 0 };
        await this.touch("touchStart", [stick, camera]);
        await DevtoolsSession.pause(GesturesCheck.kStepMilliseconds);
        await this.slide([stick, camera]);
        const turned = await this.observed(since, ['The arena decided "claim" for "stick" by "claimed".', "A finger turned the camera while the stick leaned 1.00, with 1 of the fingers in the touches of the app."]);
        await this.touch("touchEnd", []);
        this.session.step("the stick keeps its finger past its circle while a second finger turns the camera", turned);
    }

    // The browser keeps the keys that reload and zoom the page and that open its tools, which the page then cancels neither, while the keys that would move the page do nothing but reach the app.
    async leavesTheKeysOfTheBrowser() {
        const session = this.session;
        await session.evaluate("window.haylenCanceledKeys = []; window.addEventListener('keydown', (event) => window.haylenCanceledKeys.push([event.code, event.defaultPrevented].join(' ')));");
        const keys = [["F5", "F5", 116, 0], ["F12", "F12", 123, 0], ["KeyR", "r", 82, 2], ["Minus", "-", 189, 2], ["ArrowDown", "ArrowDown", 40, 0]];
        for (const [code, key, windowsVirtualKeyCode, modifiers] of keys) {
            await session.send("Input.dispatchKeyEvent", { type: "rawKeyDown", code, key, windowsVirtualKeyCode, modifiers });
            await session.send("Input.dispatchKeyEvent", { type: "keyUp", code, key, windowsVirtualKeyCode, modifiers });
        }

        const canceled = await session.evaluate("window.haylenCanceledKeys.join(', ')");
        session.step("leaves the keys of the browser to it", canceled === "F5 false, F12 false, KeyR false, Minus false, ArrowDown true");
    }

    // The app logs the gestures in their order, so what a drag did wrong lies before the lines of the gesture after it. A page that `waits` also gives the app time to log a line that comes late.
    async heardNoWrongLine(waits) {
        if (waits) {
            await DevtoolsSession.pause(GesturesCheck.kQuietMilliseconds);
        }

        const log = this.session.log;
        const pressed = log.slice(this.shelfStart).some((line) => line.includes("took a tap."));
        const scrolled = log.slice(this.sliderStart, this.listStart).some((line) => line.includes('The arena decided "scrollVertical" for "list"'));
        this.session.step("no drag presses a button or scrolls the list under the slider", !pressed && !scrolled);
    }

    // The places of the nodes that the app told before it said that it is ready.
    static readPlaces(log) {
        const places = new Map();
        for (const line of log) {
            const match = GesturesCheck.kPlace.exec(line);
            if (match) {
                places.set(match[1], { x: Number(match[2]), y: Number(match[3]) });
            }
        }
        return places;
    }

    static async run([port, url]) {
        const session = await DevtoolsSession.attach(port);
        await session.send("Page.bringToFront");
        await session.send("Emulation.setTouchEmulationEnabled", { enabled: true, maxTouchPoints: 5 });
        await session.send("Emulation.setDeviceMetricsOverride", { width: 1024, height: 768, deviceScaleFactor: 2, mobile: true, screenOrientation: { type: "landscapePrimary", angle: 90 } });
        await session.navigate(url);

        if (await session.stepOnLine("ready", "The gestures check is ready", { seconds: 60, since: 0 })) {
            const canvas = await session.evaluate(GesturesCheck.kCanvas);
            const check = new GesturesCheck(session, canvas, GesturesCheck.readPlaces(session.log));
            await check.tapsAButton();
            await check.scrollsTheShelf();
            await check.movesTheSlider();
            await check.scrollsTheList();
            await check.turnsTheCameraBesideTheStick();
            await check.leavesTheKeysOfTheBrowser();
            await check.heardNoWrongLine(new URL(url).searchParams.get("hosting") !== "worker");
        }

        DevtoolsSession.print(session.report());
    }
}

await GesturesCheck.run(process.argv.slice(2));
