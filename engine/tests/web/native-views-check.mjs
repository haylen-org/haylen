// Opens the page of the native views check in a headless browser over its debugging protocol, then clicks, tabs and scrolls through the app and prints what happened as JSON. The app shows a menu button, a button that changes the parameters of the view and a button over a list that scrolls, which holds a focusable native view of a plugin, a panel of two buttons of the page, and a button after it. The element of the view must lie in the mirror of the UI for screen readers in the place of its node and on the box of its node, a click on the view must reach the view, the menu that opens over the view must take its clicks, Tab and Shift and Tab must pass through the controls of the view in the order of the GUI, the view must follow its node as the list scrolls, and the node of the panel, which takes no parameters once it is made, must report the failure when the app changes them.
// Run it with Node: `node native-views-check.mjs <debugging port> <page address>`.
import { DevtoolsSession } from "./support/devtools-session.mjs";

class NativeViewsCheck {
    // The wrapper of the view, which the page names by the number of the view, and the element of its node in the mirror, which owns the wrapper.
    static kFind = `const wrapper = document.querySelector("[id^='haylen-native-view-']"); const owner = wrapper === null ? null : document.querySelector("#haylen-accessibility [aria-owns='" + wrapper.id + "']");`;
    static kBox = "const box = (node) => { const rect = node.getBoundingClientRect(); return { left: rect.left, top: rect.top, width: rect.width, height: rect.height }; };";
    // The labels of the elements of the mirror in the order of the page, with the element that owns the view as "view".
    static kOrder = `(() => { ${NativeViewsCheck.kFind} return [...document.querySelectorAll("#haylen-accessibility [role]")].map((node) => (node === owner ? "view" : node.getAttribute("aria-label"))).filter((label) => ["Before", "view", "After"].includes(label)); })()`;
    // The box of the wrapper of the view and the box of the element of its node in the mirror, in CSS pixels of the page.
    static kPlaces = `(() => { ${NativeViewsCheck.kFind} ${NativeViewsCheck.kBox} return wrapper === null || owner === null ? null : { view: box(wrapper), node: box(owner) }; })()`;
    static kThirdItem = `(() => [...document.querySelectorAll("#haylen-accessibility [role='menuitem']")].some((each) => each.getAttribute("aria-label") === "Third") || null)()`;
    // The two boxes may differ by the rounding of a pixel of the canvas.
    static kTolerance = 1.5;
    // The pause between the press and the release of a click, longer than a frame, and between the polls of a place.
    static kPressMilliseconds = 60;
    static kPollMilliseconds = 100;
    static kPolls = 50;
    // The distance that a scroll of the list must move the view, in CSS pixels.
    static kScrolled = 20;
    static kShift = 8;

    constructor(session) {
        this.session = session;
    }

    // The middle of the element of the mirror whose label and role are given, or of the button of the view with the text, in CSS pixels of the page.
    async findMirrored(role, label) {
        return this.session.evaluate(`(() => { const node = [...document.querySelectorAll("#haylen-accessibility [role='${role}']")].find((each) => each.getAttribute("aria-label") === "${label}"); if (node === undefined) { return null; } const rect = node.getBoundingClientRect(); return { x: rect.left + rect.width / 2, y: rect.top + rect.height / 2 }; })()`);
    }

    async findInView(text) {
        return this.session.evaluate(`(() => { const button = [...document.querySelectorAll("[id^='haylen-native-view-'] button")].find((each) => each.textContent === "${text}"); if (button === undefined) { return null; } const rect = button.getBoundingClientRect(); return { x: rect.left + rect.width / 2, y: rect.top + rect.height / 2 }; })()`);
    }

    // Polls the page until the expression answers something other than null, within the polls of the check.
    async poll(expression) {
        for (let attempt = 0; attempt < NativeViewsCheck.kPolls; ++attempt) {
            const answer = await this.session.evaluate(expression);
            if (answer !== null && answer !== undefined) {
                return answer;
            }

            await DevtoolsSession.pause(NativeViewsCheck.kPollMilliseconds);
        }

        return null;
    }

    async click(point) {
        await this.session.send("Input.dispatchMouseEvent", { type: "mouseMoved", x: point.x, y: point.y, button: "none" });
        await this.session.send("Input.dispatchMouseEvent", { type: "mousePressed", x: point.x, y: point.y, button: "left", clickCount: 1 });
        await DevtoolsSession.pause(NativeViewsCheck.kPressMilliseconds);
        await this.session.send("Input.dispatchMouseEvent", { type: "mouseReleased", x: point.x, y: point.y, button: "left", clickCount: 1 });
    }

    async tab(backward) {
        const modifiers = backward ? NativeViewsCheck.kShift : 0;
        for (const type of ["keyDown", "keyUp"]) {
            await this.session.send("Input.dispatchKeyEvent", { type, key: "Tab", code: "Tab", windowsVirtualKeyCode: 9, modifiers });
            await DevtoolsSession.pause(DevtoolsSession.kKeyMilliseconds);
        }
    }

    static isOnNode(places) {
        const keys = ["left", "top", "width", "height"];
        return places !== null && keys.every((key) => Math.abs(places.view[key] - places.node[key]) <= NativeViewsCheck.kTolerance);
    }

    // Waits until the view lies on its node in two polls in a row with the same place, which a glide of the list has ended by, and answers that place, from a place that the view left by `moved` pixels upward when it is given.
    async settledPlaces(moved = null) {
        let last = null;
        for (let attempt = 0; attempt < NativeViewsCheck.kPolls; ++attempt) {
            const places = await this.session.evaluate(NativeViewsCheck.kPlaces);
            const away = moved === null || (places !== null && moved.view.top - places.view.top >= NativeViewsCheck.kScrolled);
            if (away && NativeViewsCheck.isOnNode(places) && last !== null && places.view.top === last.view.top) {
                return places;
            }

            last = NativeViewsCheck.isOnNode(places) ? places : null;
            await DevtoolsSession.pause(NativeViewsCheck.kPollMilliseconds);
        }

        return null;
    }

    // Presses Tab, or Shift and Tab, and waits for the line of the app that tells where the focus went.
    async tabTo(name, backward, line) {
        const since = this.session.log.length;
        await this.tab(backward);
        return this.session.stepOnLine(name, line, { since });
    }

    async clickTo(name, point, line, avoided) {
        if (point === null) {
            return this.session.step(name, false);
        }

        const since = this.session.log.length;
        await this.click(point);
        const heard = await this.session.waitForLine(line, { since });
        const wrong = avoided !== undefined && this.session.log.slice(since).some((each) => each.includes(avoided));
        return this.session.step(name, heard && !wrong);
    }

    async follow() {
        const session = this.session;
        if (!(await session.stepOnLine("ready", "The native views check is ready.", { seconds: 60, since: 0 }))) {
            return;
        }

        const order = await this.poll(`(() => { const order = ${NativeViewsCheck.kOrder}; return order.join(" ") === "Before view After" ? order : null; })()`);
        if (!session.step("the mirror holds the view in the place of its node", order !== null)) {
            return;
        }

        const placed = await this.settledPlaces();
        if (!session.step("the view lies on its node", placed !== null)) {
            return;
        }

        if (!(await this.clickTo("a click on the view reaches the view", await this.findInView("Inside one"), "heard pressed on inside one"))) {
            return;
        }

        const menu = await this.findMirrored("button", "Menu");
        if (menu !== null) {
            await this.click(menu);
        }

        if (!session.step("the menu opens", menu !== null && (await this.poll(NativeViewsCheck.kThirdItem)) !== null)) {
            return;
        }

        if (!(await this.clickTo("the menu over the view takes its clicks", await this.findMirrored("menuitem", "Third"), "picked third", "heard pressed"))) {
            return;
        }

        // The canvas takes the keys, as the window of a person who clicked into the app does, with the focus of the GUI on the button before the view.
        const before = await this.findMirrored("button", "Before");
        if (!(await this.clickTo("the button before the view takes the focus", before, "focused before"))) {
            return;
        }

        const tabs = [
            ["Tab enters the view at its first control", false, "heard focused on inside one"],
            ["Tab moves among the controls of the view", false, "heard focused on inside two"],
            ["Tab leaves the view for the control after its node", false, "focused after"],
            ["Shift and Tab enter the view at its last control", true, "heard focused on inside two"],
            ["Shift and Tab move among the controls of the view", true, "heard focused on inside one"],
            ["Shift and Tab leave the view for the control before its node", true, "focused before"],
        ];
        for (const [name, backward, line] of tabs) {
            if (!(await this.tabTo(name, backward, line))) {
                return;
            }
        }

        const after = await this.findMirrored("button", "After");
        if (after === null) {
            session.step("the view follows its node through a scroll", false);
            return;
        }

        // A wheel scrolls what lies under the pointer, which a person moves there first.
        await session.send("Input.dispatchMouseEvent", { type: "mouseMoved", x: after.x, y: after.y, button: "none" });
        await DevtoolsSession.pause(NativeViewsCheck.kPollMilliseconds);
        await session.send("Input.dispatchMouseEvent", { type: "mouseWheel", x: after.x, y: after.y, deltaX: 0, deltaY: 120 });
        if (!session.step("the view follows its node through a scroll", (await this.settledPlaces(placed)) !== null)) {
            return;
        }

        await this.clickTo("a view that takes no parameters fails when they change", await this.findMirrored("button", "Change"), "lost its view: The view takes no parameters once it is made.");
    }

    static async run([port, url]) {
        const session = await DevtoolsSession.attach(port);
        await session.send("Page.bringToFront");
        await session.send("Emulation.setFocusEmulationEnabled", { enabled: true });
        await session.send("Emulation.setDeviceMetricsOverride", { width: 1280, height: 800, deviceScaleFactor: 1, mobile: false });
        await session.navigate(url);
        await new NativeViewsCheck(session).follow();
        DevtoolsSession.print(session.report());
    }
}

await NativeViewsCheck.run(process.argv.slice(2));
