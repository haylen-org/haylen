// Opens the page of the screens check in a headless browser over its debugging protocol, sets what the browser answers to the Window Management API, presses the key of the app that asks to see every screen and follows the log of the page, then prints what happened as JSON. The browser has two screens. With "granted" the app must see both, with "denied" the request must fail with the code "denied", and with "missing" the browser has no Window Management API and the request must fail with the code "unsupported".
// Run it with Node: `node screens-check.mjs <debugging port> <page address> <granted|denied|missing>`.
import { DevtoolsSession } from "./support/devtools-session.mjs";

class ScreensCheck {
    static kAnswers = {
        granted: ["sees every screen", "The screens check sees every screen, 2 displays."],
        denied: ["refused", 'The screens check got the code "denied"'],
        missing: ["unsupported", 'The screens check got the code "unsupported"'],
    };

    static async run([port, url, mode]) {
        const session = await DevtoolsSession.attach(port);
        // The page takes the focus, as the window that a person types into has it, since the browser counts a key as an input of the person only on a page with the focus.
        await session.send("Page.bringToFront");
        if (mode === "missing") {
            await session.addScript("delete window.getScreenDetails;");
        } else {
            await session.send("Browser.setPermission", { permission: { name: "window-management" }, setting: mode, origin: new URL(url).origin }, null);
        }

        await session.navigate(url);

        if (await session.stepOnLine("ready", "The screens check is ready", { seconds: 60 })) {
            const since = session.log.length;
            await session.pressSpace();
            const [name, text] = ScreensCheck.kAnswers[mode];
            await session.stepOnLine(name, text, { since });
        }

        DevtoolsSession.print(session.report());
    }
}

await ScreensCheck.run(process.argv.slice(2));
