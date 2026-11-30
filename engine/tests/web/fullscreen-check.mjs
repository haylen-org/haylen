// Opens the page of the fullscreen check in a headless browser over its debugging protocol, presses the keys of the app that change fullscreen and follows the log of the page, then prints what happened as JSON. Each promise of the app must settle once the window reports the mode it asked for, and a change that a newer one replaces must fail with the code "denied" while the page ends in the mode of the newer change.
// Run it with Node: `node fullscreen-check.mjs <debugging port> <page address>`.
import { DevtoolsSession } from "./support/devtools-session.mjs";

class FullscreenCheck {
    static async run([port, url]) {
        const session = await DevtoolsSession.attach(port);
        // The page takes the focus, as the window that a person types into has it, since the browser counts a key as an input of the person only on a page with the focus.
        await session.send("Page.bringToFront");
        await session.navigate(url);

        if (await session.stepOnLine("ready", "The fullscreen check is ready", { seconds: 60 })) {
            let since = session.log.length;
            await session.pressLetter("f");
            await session.stepOnLine("entered", 'saw "enter" settle, and the window reports true.', { since });
            await session.stepOnLine("heard", "heard the window change to true.", { since });
            since = session.log.length;
            await session.pressLetter("l");
            await session.stepOnLine("left", 'saw "leave" settle, and the window reports false.', { since });
            since = session.log.length;
            await session.pressLetter("r");
            await session.stepOnLine("replaced", 'saw "replaced" fail with "denied"', { since });
            if (await session.stepOnLine("replacing", 'saw "replacing" settle, and the window reports false.', { since })) {
                await DevtoolsSession.pause(1000);
                session.step("ends windowed", !(await session.evaluate("document.fullscreenElement !== null")));
            }
        }

        DevtoolsSession.print(session.report());
    }
}

await FullscreenCheck.run(process.argv.slice(2));
