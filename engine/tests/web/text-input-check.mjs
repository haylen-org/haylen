// Opens the page of the text input check in a headless browser over its debugging protocol, taps or clicks each field of the sheet of the app with a press and a release that arrive at once and types right after, then prints what happened as JSON. Each field must take the keys typed after its press, also the second field while the first one edits. With "touch" the browser emulates a phone with a touch screen, and with "mouse" a desktop window whose mouse rests on the surface of the sheet before each click.
// Run it with Node: `node text-input-check.mjs <debugging port> <page address> <touch|mouse>`.
import { DevtoolsSession } from "./support/devtools-session.mjs";

class TextInputCheck {
    // The places of the fields in the page, from the fields that the engine lists to the text fields of the page side.
    static kFields = "(() => { const fields = Module.haylenPage?.textFields?.fields ?? []; const canvas = Module.canvas; const box = canvas.getBoundingClientRect(); const scale = box.width / canvas.width; return fields.map((field) => ({ x: box.left + (field.bounds[0] + field.bounds[2] / 2) * scale, y: box.top + (field.bounds[1] + field.bounds[3] / 2) * scale, top: box.top + field.bounds[1] * scale, bottom: box.top + (field.bounds[1] + field.bounds[3]) * scale })); })()";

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
            if (fields.length === 2 && shown === previous) {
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
            await session.send("Emulation.setDeviceMetricsOverride", { width: 390, height: 844, deviceScaleFactor: 3, mobile: true, screenOrientation: { type: "portraitPrimary", angle: 0 } });
        } else {
            await session.send("Emulation.setDeviceMetricsOverride", { width: 1280, height: 800, deviceScaleFactor: 2, mobile: false });
        }

        await session.navigate(url);

        if (await session.stepOnLine("ready", "The text input check is ready", { seconds: 60, since: 0 })) {
            const check = new TextInputCheck(session, touch);
            const fields = await check.readFields();
            if (fields.length === 2) {
                const rest = { x: fields[0].x, y: (fields[0].bottom + fields[1].top) / 2 };
                await check.typeInto("the first field took the keys", fields[0], rest, "ana", 'The fields hold "ana" and "".');
                await check.typeInto("the second field took the keys", fields[1], rest, "pw", 'The fields hold "ana" and "pw".');
            }
        }

        DevtoolsSession.print(session.report());
    }
}

await TextInputCheck.run(process.argv.slice(2));
