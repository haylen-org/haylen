// Opens the page of the gamepads check in a headless browser over its debugging protocol, gives the page a Gamepad API whose gamepads the driver connects, presses, disconnects and connects again the way a browser reports them, and follows the log of the page, then prints what happened as JSON. Two gamepads press different face buttons, so the app must see each one in its own slot, keep the second one in its slot while the first one is gone and see the first one back in its slot once it connects again.
// Run it with Node: `node gamepads-check.mjs <debugging port> <page address>`.
import { DevtoolsSession } from "./support/devtools-session.mjs";

class GamepadsCheck {
    // The Gamepad API of the page lists the gamepads of `haylenPads` by their index, as a browser lists the gamepads it keeps, and tells the page of each connection and disconnection through the events of the window. A gamepad connects with no button down and then presses a face button of the standard mapping, and its timestamp moves on at every read, as the gamepad of a browser does while it reports.
    static kGamepadApi = `
        window.haylenPads = [null, null, null, null];
        Object.defineProperty(navigator, "getGamepads", { configurable: true, value: () => window.haylenPads.slice() });
        const announce = (type, pad) => {
            const event = new Event(type);
            Object.defineProperty(event, "gamepad", { value: pad });
            window.dispatchEvent(event);
        };
        window.haylenConnectPad = (index, name) => {
            const pad = {
                index,
                id: name + " (STANDARD GAMEPAD Vendor: 054c Product: 09cc)",
                connected: true,
                mapping: "standard",
                buttons: Array.from({ length: 17 }, () => ({ pressed: false, touched: false, value: 0 })),
                axes: [0, 0, 0, 0],
            };
            Object.defineProperty(pad, "timestamp", { get: () => performance.now() });
            window.haylenPads[index] = pad;
            announce("gamepadconnected", pad);
        };
        window.haylenPress = (index, button) => {
            window.haylenPads[index].buttons[button] = { pressed: true, touched: true, value: 1 };
        };
        window.haylenDisconnectPad = (index) => {
            const pad = window.haylenPads[index];
            pad.connected = false;
            window.haylenPads[index] = null;
            announce("gamepaddisconnected", pad);
        };
    `;

    // The steps after the start, each an action of the gamepads and the line of the app that tells what it sees. The button 0 of the standard mapping is the south button and the button 1 the east button.
    static kSteps = [
        ["connected two gamepads", 'haylenConnectPad(0, "First Pad"); haylenConnectPad(1, "Second Pad");', "The gamepads check sees slot 1 idle, slot 2 idle"],
        ["told two gamepads apart", "haylenPress(0, 0); haylenPress(1, 1);", "The gamepads check sees slot 1 south, slot 2 east"],
        ["kept the other in its slot", "haylenDisconnectPad(0);", "The gamepads check sees slot 1 free, slot 2 east"],
        ["reconnected in its place", 'haylenConnectPad(0, "First Pad");', "The gamepads check sees slot 1 idle, slot 2 east"],
        ["pressed again in its place", "haylenPress(0, 0);", "The gamepads check sees slot 1 south, slot 2 east"],
    ];

    static async run([port, url]) {
        const session = await DevtoolsSession.attach(port);
        await session.addScript(GamepadsCheck.kGamepadApi);
        await session.navigate(url);

        if (await session.stepOnLine("ready", "The gamepads check is ready", { seconds: 60 })) {
            for (const [name, action, line] of GamepadsCheck.kSteps) {
                const since = session.log.length;
                await session.evaluate(action);
                if (!(await session.stepOnLine(name, line, { since }))) {
                    break;
                }
            }
        }

        DevtoolsSession.print(session.report());
    }
}

await GamepadsCheck.run(process.argv.slice(2));
