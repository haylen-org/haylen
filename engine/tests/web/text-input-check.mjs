// Opens the page of the text input check in a headless browser over its debugging protocol, taps or clicks each field of the sheet of the app with a press and a release that arrive at once and types right after, then prints what happened as JSON. The app takes landscape and focuses its first field on its own as its sheet opens. A phone held in portrait shows the turn screen, under which no text field of the page takes the focus, and once it turns, the field that the app focused waits for a tap before its text field takes the focus, also a field that the app focuses right after the person tapped a button, so no keyboard of a phone opens for a field that the person did not tap, while a desktop window gives that text field the focus at once. Each field must take the keys typed after its press, also the second text field while the first one edits through the same text field of the page and the secret field while the second one edits, and the text field of the page that edits it must hold its text and select it, which the style of the page that takes the gestures of the browser away leaves to fields. The text area, whose paragraph is taller than its rows, must start editing at a tap or a click, scroll its paragraph under a finger that drags it or the wheel that turns over it, which two screenshots tell, and keep editing and taking the keys after it. The page address may name the Worker mode with `hosting=worker`. With "touch" the browser emulates a phone with a touch screen, and with "mouse" a desktop window whose mouse rests on the surface of the sheet before each click.
// Run it with Node: `node text-input-check.mjs <debugging port> <page address> <touch|mouse>`.
import { DevtoolsSession } from "./support/devtools-session.mjs";
import { Screenshot } from "./support/screenshot.mjs";

class TextInputCheck {
    // The places of the fields in the page, from the fields that the engine lists to the text fields of the page side.
    static kFields = "(() => { const fields = Module.haylenPage?.textFields?.fields ?? []; const canvas = Module.canvas; const box = canvas.getBoundingClientRect(); const scale = box.width / canvas.width; return fields.map((field) => ({ x: box.left + (field.bounds[0] + field.bounds[2] / 2) * scale, y: box.top + (field.bounds[1] + field.bounds[3] / 2) * scale, top: box.top + field.bounds[1] * scale, bottom: box.top + (field.bounds[1] + field.bounds[3]) * scale, right: box.left + (field.bounds[0] + field.bounds[2]) * scale })); })()";

    // The text field of the page that edits a field: whether it holds the text typed into the field, lets the person select text and selects all of it.
    static kSelection = '(() => { const field = document.activeElement; if (!(field instanceof HTMLInputElement || field instanceof HTMLTextAreaElement)) { return false; } const style = getComputedStyle(field); field.setSelectionRange(0, field.value.length); return field.value.includes("pw") && style.userSelect !== "none" && style.webkitUserSelect !== "none" && field.selectionEnd - field.selectionStart === field.value.length; })()';

    // Whether the page tells the engine of a caret that the browser moved and did not report yet, on the revision that the person saw, before the engine writes its own text and caret over it, as a frame that takes the End key does right after an arrow.
    static kUntoldMove = '(() => { const page = Module.haylenPage; const fields = page.textFields; const field = fields.field; const target = fields.active; if (!field || !target || target.value.length < 2) { return false; } const told = []; page.callEngine = (name, types, values) => told.push({ name, values }); try { target.setSelectionRange(1, 1); fields.edit({ ...field, revision: field.revision + 1, text: target.value, selectionStart: 2, selectionEnd: 2 }); } finally { delete page.callEngine; fields.field = field; } const first = told[0]; return first !== undefined && first.name === "haylen_web_text_edited" && first.values[1] === field.revision && first.values[3] === 1 && first.values[4] === 1 && target.selectionStart === 2; })()';

    // Whether the keys that a person presses between a tap on a field and the editing of the engine act on the text that comes with the editing: from the end of "abcd", an arrow to the left, an "x", an arrow with Shift, a "y" in place of what it selected, and two times Backspace, of which the browser takes the first one in the element.
    static kKeysBeforeEditing = `(() => {
        const fields = Module.haylenPage.textFields;
        const editing = fields.field;
        const field = { ...editing, id: 1234, multiline: false, password: false, autocomplete: "off", choosing: false, rowMoves: false, maxLength: 0, text: "abcd", selectionStart: 4, selectionEnd: 4, selectionBackward: false };
        const target = fields.element("textarea");
        const told = [];
        const page = Module.haylenPage;
        const press = (key, shiftKey = false) => target.dispatchEvent(new KeyboardEvent("keydown", { key, shiftKey, bubbles: true, cancelable: true }));
        const write = (text, start = target.selectionStart) => {
            target.setRangeText(text, start, target.selectionEnd, "end");
            target.dispatchEvent(new Event("input"));
        };
        page.callEngine = (name, types, values) => told.push({ name, values });
        try {
            fields.tapped = { field, target, keys: [], wrote: false };
            target.value = "";
            press("ArrowLeft");
            write("x");
            press("ArrowRight", true);
            write("y");
            write("", 0);
            press("Backspace");
            fields.edit(field);
        } finally {
            delete page.callEngine;
            fields.field = editing;
        }
        const edited = told.filter((call) => call.name === "haylen_web_text_edited").pop();
        return edited !== undefined && edited.values[2] === "abc" && edited.values[3] === 3 && edited.values[4] === 3;
    })()`;

    // Whether a text field of the page has the focus, whether the engine edits a field through the page and whether the turn screen shows.
    static kFocus = '(() => { const field = document.activeElement; const turn = document.getElementById("turn"); return { field: field instanceof HTMLInputElement || field instanceof HTMLTextAreaElement, editing: (Module.haylenPage?.textFields?.field ?? null) !== null, turn: turn !== null && !turn.hidden }; })()';

    // The moves of a finger that drags the text area.
    static kDragSteps = 12;
    // The share of the pixels of the text area that a scroll of its paragraph changes at least, more than the caret, which blinks between two screenshots, covers.
    static kScrolledShare = 0.03;
    // How far two pixels differ at least when one shows a letter and the other the field behind it.
    static kLetterContrast = 60;

    constructor(session, touch) {
        this.session = session;
        this.touch = touch;
    }

    // The places of the fields once both show and the sheet that rises with them rests.
    async readFields() {
        const deadline = Date.now() + 10000;
        let previous = "";
        let fields = [];
        while (Date.now() < deadline) {
            fields = (await this.session.evaluate(TextInputCheck.kFields)) ?? [];
            const shown = JSON.stringify(fields);
            if (fields.length === 4 && shown === previous) {
                return fields;
            }

            previous = shown;
            await DevtoolsSession.pause(300);
        }

        return [];
    }

    // A press and a release that arrive at once, after the mouse rested on the surface of the sheet between the fields, where it hovers the surface.
    async press(field, rest) {
        const session = this.session;
        if (this.touch) {
            await session.send("Input.dispatchTouchEvent", { type: "touchStart", touchPoints: [{ x: field.x, y: field.y }] });
            await session.send("Input.dispatchTouchEvent", { type: "touchEnd", touchPoints: [] });
            return;
        }

        await session.send("Input.dispatchMouseEvent", { type: "mouseMoved", x: rest.x, y: rest.y });
        await DevtoolsSession.pause(500);
        await session.send("Input.dispatchMouseEvent", { type: "mouseMoved", x: field.x, y: field.y });
        await session.send("Input.dispatchMouseEvent", { type: "mousePressed", x: field.x, y: field.y, button: "left", clickCount: 1 });
        await session.send("Input.dispatchMouseEvent", { type: "mouseReleased", x: field.x, y: field.y, button: "left", clickCount: 1 });
    }

    async type(text) {
        for (const key of text) {
            const code = `Key${key.toUpperCase()}`;
            const keyCode = key.toUpperCase().charCodeAt(0);
            await this.session.send("Input.dispatchKeyEvent", { type: "keyDown", key, code, text: key, windowsVirtualKeyCode: keyCode });
            await this.session.send("Input.dispatchKeyEvent", { type: "keyUp", key, code, windowsVirtualKeyCode: keyCode });
        }
    }

    // The phone in portrait or in landscape, with a touch screen without hover, which the page takes for a device that turns.
    static hold(session, orientation) {
        const portrait = orientation === "portrait";
        const metrics = { width: portrait ? 390 : 844, height: portrait ? 844 : 390, deviceScaleFactor: 3, mobile: true, screenOrientation: { type: portrait ? "portraitPrimary" : "landscapePrimary", angle: portrait ? 0 : 90 } };
        return session.send("Emulation.setDeviceMetricsOverride", metrics);
    }

    // The button right of the first field, which touches it, so a point just past the right edge of the field lies on it.
    static nextButton(fields) {
        return { x: fields[0].right + 8, y: fields[0].y };
    }

    // Records whether a text field of the page has the focus as `field` says, once the engine edits the field that the app focused through the page and the turn screen shows as `turn` says.
    async focusState(name, field, turn) {
        const deadline = Date.now() + 10000;
        let state = (await this.session.evaluate(TextInputCheck.kFocus)) ?? {};
        while (Date.now() < deadline && !(state.editing && state.turn === turn)) {
            await DevtoolsSession.pause(200);
            state = (await this.session.evaluate(TextInputCheck.kFocus)) ?? {};
        }

        this.session.step(name, state.editing === true && state.turn === turn && state.field === field);
    }

    // A finger that drags the text area upward from near its bottom, or the wheel turned down over it, either of which scrolls its paragraph.
    async scroll(area) {
        const session = this.session;
        const x = area.x;
        if (!this.touch) {
            await session.send("Input.dispatchMouseEvent", { type: "mouseWheel", x, y: area.y, deltaX: 0, deltaY: 120 });
            return;
        }

        const from = area.bottom - (area.bottom - area.top) / 5;
        const to = area.top + (area.bottom - area.top) / 5;
        // The finger moves without waiting for the answers of the browser, so a busy machine never holds it still for as long as the press that selects a word.
        const sent = [session.send("Input.dispatchTouchEvent", { type: "touchStart", touchPoints: [{ x, y: from }] })];
        for (let step = 1; step <= TextInputCheck.kDragSteps; step += 1) {
            sent.push(session.send("Input.dispatchTouchEvent", { type: "touchMove", touchPoints: [{ x, y: from + ((to - from) * step) / TextInputCheck.kDragSteps }] }));
            await DevtoolsSession.pause(16);
        }

        sent.push(session.send("Input.dispatchTouchEvent", { type: "touchEnd", touchPoints: [] }));
        await Promise.all(sent);
    }

    // The pixels of the inside of the text area, whose place is in points of the page while the screenshot has the pixels of the screen.
    async read(area) {
        const density = await this.session.evaluate("devicePixelRatio");
        const pixel = await Screenshot.capture(this.session);
        const pixels = [];
        for (let y = Math.ceil(area.top * density); y < area.bottom * density; y += 1) {
            for (let x = Math.ceil((2 * area.x - area.right) * density); x < area.right * density; x += 1) {
                pixels.push(pixel(x, y));
            }
        }

        return pixels;
    }

    // Whether the text of the area moved between two readings of its pixels.
    static hasScrolled(before, after) {
        const changed = before.filter((pixel, index) => pixel.some((value, channel) => Math.abs(value - after[index][channel]) >= TextInputCheck.kLetterContrast));
        return before.length > 0 && changed.length >= before.length * TextInputCheck.kScrolledShare;
    }

    // Waits until the page shows the text of the area at another place than its pixels before the scroll, which a slow machine takes a while to draw.
    async showsScroll(area, before) {
        const deadline = Date.now() + 10000;
        while (Date.now() < deadline) {
            await DevtoolsSession.pause(200);
            if (TextInputCheck.hasScrolled(before, await this.read(area))) {
                return true;
            }
        }

        return false;
    }

    async typeInto(name, field, rest, text, held) {
        const since = this.session.log.length;
        await this.press(field, rest);
        await this.type(text);
        await this.session.stepOnLine(name, held, { since });
    }

    static async run([port, url, mode]) {
        const session = await DevtoolsSession.attach(port);
        // The page takes the focus, as the window that a person types into has it.
        await session.send("Page.bringToFront");
        const touch = mode === "touch";
        if (touch) {
            await session.send("Emulation.setTouchEmulationEnabled", { enabled: true, maxTouchPoints: 5 });
            await TextInputCheck.hold(session, "portrait");
        } else {
            await session.send("Emulation.setDeviceMetricsOverride", { width: 1280, height: 800, deviceScaleFactor: 2, mobile: false });
        }

        await session.navigate(url);

        const ready = await session.stepOnLine("ready", "The text input check is ready", { seconds: 60, since: 0 });
        if (ready && (await session.stepOnLine("the app focused a field", "The app focused the first field", { seconds: 30, since: 0 }))) {
            const check = new TextInputCheck(session, touch);
            if (touch) {
                await check.focusState("no field takes the focus under the turn screen", false, true);
                await TextInputCheck.hold(session, "landscape");
                await check.focusState("the field that the app focused waits for a tap", false, false);
            } else {
                await check.focusState("the field that the app focused takes the keys at once", true, false);
            }

            const fields = await check.readFields();
            if (touch && fields.length === 4) {
                const since = session.log.length;
                await check.press(TextInputCheck.nextButton(fields));
                if (await session.stepOnLine("the app focused the second field", "The app focused the second field", { since })) {
                    await DevtoolsSession.pause(1000);
                    await check.focusState("a field that the app focused after a tap on a button waits for a tap", false, false);
                }
            }

            if (fields.length === 4) {
                // The text area is the tallest field, and the others keep their order.
                const area = fields.reduce((tallest, field) => (field.bottom - field.top > tallest.bottom - tallest.top ? field : tallest));
                const [name, place, secret] = fields.filter((field) => field !== area);
                const rest = { x: name.x, y: (name.bottom + place.top) / 2 };
                await check.typeInto("the first field took the keys", name, rest, "ana", 'The fields hold "ana", "" and "".');
                await check.typeInto("the second text field took the keys", place, rest, "isle", 'The fields hold "ana", "isle" and "".');
                await check.typeInto("the secret field took the keys", secret, rest, "pw", 'The fields hold "ana", "isle" and "pw".');
                session.step("the field of the page selects its text", (await session.evaluate(TextInputCheck.kSelection)) === true);
                session.step("the engine heard a move of the caret before it wrote over it", (await session.evaluate(TextInputCheck.kUntoldMove)) === true);
                session.step("the field took the keys pressed before the engine edited it", (await session.evaluate(TextInputCheck.kKeysBeforeEditing)) === true);

                const started = /The text area starts with (\d+) characters/.exec(session.log.join("\n"));
                const length = started === null ? 0 : Number(started[1]);
                await check.typeInto("the text area took a tap and the keys", area, rest, "sal", `The text area holds ${length + 3} characters.`);
                const before = await check.read(area);
                await check.scroll(area);
                session.step("the text area scrolled", await check.showsScroll(area, before));
                await check.focusState("the text area keeps editing after it scrolled", true, false);
                const since = session.log.length;
                await check.type("mar");
                await session.stepOnLine("the text area took the keys after it scrolled", `The text area holds ${length + 6} characters.`, { since });
            }
        }

        DevtoolsSession.print(session.report());
    }
}

await TextInputCheck.run(process.argv.slice(2));
