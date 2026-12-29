// Opens the page of the orientation check in a headless browser that emulates a phone over its debugging protocol, turns the phone and presses the keys of the app that lock the orientation, then prints what happened as JSON. A phone held in portrait shows the turn screen of the page over an app that takes landscape while the app runs on under it, the screen goes away once the phone turns, and the lock of the app replaces the orientation of "haylen.json".
// Run it with Node: `node orientation-check.mjs <debugging port> <page address>`.
import { DevtoolsSession } from "./support/devtools-session.mjs";

class OrientationCheck {
    static kTurnScreen = '(() => { const turn = document.getElementById("turn"); return { shown: !turn.hidden, caption: document.getElementById("turn-caption").textContent }; })()';

    // The phone has a touch screen without hover, which the page takes for a device that turns.
    static hold(session, orientation) {
        const portrait = orientation === "portrait";
        const metrics = { width: portrait ? 390 : 844, height: portrait ? 844 : 390, deviceScaleFactor: 2, mobile: true, screenOrientation: { type: portrait ? "portraitPrimary" : "landscapePrimary", angle: portrait ? 0 : 90 } };
        return session.send("Emulation.setDeviceMetricsOverride", metrics);
    }

    static matches(state, shown, orientation) {
        return state.shown === shown && (!shown || state.caption.includes(orientation));
    }

    // Waits until the turn screen shows or hides, with the caption that names the orientation when it shows, and records whether it did within the seconds.
    static async screenState(session, name, shown, orientation, seconds = 10) {
        const deadline = Date.now() + seconds * 1000;
        let state = await session.evaluate(OrientationCheck.kTurnScreen);
        while (Date.now() < deadline && !OrientationCheck.matches(state, shown, orientation)) {
            await DevtoolsSession.pause(200);
            state = await session.evaluate(OrientationCheck.kTurnScreen);
        }

        session.step(name, OrientationCheck.matches(state, shown, orientation));
    }

    // The browser of the check locks no screen, so the button takes the turn screen away and leaves the window upright, and the next lock of the app asks again.
    static async playAnyway(session) {
        await OrientationCheck.hold(session, "portrait");
        let since = session.log.length;
        await session.pressLetter("l");
        await session.waitForLine("locked landscape", { since });
        await OrientationCheck.screenState(session, "shown for landscape again", true, "landscape");
        await session.evaluate('document.getElementById("turn-play").click()');
        await OrientationCheck.screenState(session, "hidden to play anyway", false);
        since = session.log.length;
        await session.pressLetter("a");
        await session.waitForLine("lets the screen turn", { since });
        since = session.log.length;
        await session.pressLetter("l");
        await session.waitForLine("locked landscape", { since });
        await OrientationCheck.screenState(session, "shown for a new lock", true, "landscape");
    }

    static async run([port, url]) {
        const session = await DevtoolsSession.attach(port);
        await session.send("Page.bringToFront");
        await session.send("Emulation.setTouchEmulationEnabled", { enabled: true, maxTouchPoints: 5 });
        await OrientationCheck.hold(session, "portrait");
        await session.navigate(url);

        if (await session.stepOnLine("ready", "The orientation check is ready", { seconds: 60 })) {
            await session.stepOnLine("counts as mobile", 'The capability "mobileGpu" is true');
            await OrientationCheck.screenState(session, "shown in portrait", true, "landscape");
            await session.stepOnLine("runs under it", "The orientation check drew");
            await session.stepOnLine("fits its design under it", 'with its design in "fit"');
            await OrientationCheck.hold(session, "landscape");
            await OrientationCheck.screenState(session, "hidden in landscape", false);
            let since = session.log.length;
            await session.pressLetter("p");
            await session.waitForLine("locked portrait", { since });
            await OrientationCheck.screenState(session, "shown for the lock", true, "portrait");
            since = session.log.length;
            await session.pressLetter("a");
            await session.waitForLine("lets the screen turn", { since });
            await OrientationCheck.screenState(session, "hidden for any", false);
            await OrientationCheck.playAnyway(session);
        }

        DevtoolsSession.print(session.report());
    }
}

await OrientationCheck.run(process.argv.slice(2));
