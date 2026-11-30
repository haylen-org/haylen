// Opens the page of the wake lock check in a headless browser over its debugging protocol and follows the wake lock of the page through its steps, then prints what happened as JSON. With "granted" the browser grants the lock, and the check expects the lock while the app keeps the screen on, its release when the page hides, a new lock when the page shows again and its release when the app lets the screen sleep. With "refused" the browser refuses every request and with "missing" it has no Screen Wake Lock API, and the check expects a warning in the log of the page while the app runs on.
// Run it with Node: `node wake-lock-check.mjs <debugging port> <page address> <granted|refused|missing>`.
import { DevtoolsSession } from "./support/devtools-session.mjs";

class WakeLockCheck {
    // The page reports every lock that the browser grants and every release of one in its log, and the other modes refuse every request or take the API away.
    static kWatch = {
        granted: `const request = WakeLock.prototype.request;
            WakeLock.prototype.request = function (type) {
                return request.call(this, type).then((lock) => {
                    console.log("The wake lock check saw the lock taken.");
                    lock.addEventListener("release", () => console.log("The wake lock check saw the lock released."));
                    return lock;
                });
            };`,
        refused: `WakeLock.prototype.request = function () {
                return Promise.reject(new DOMException("The browser refused the wake lock.", "NotAllowedError"));
            };`,
        missing: "delete Navigator.prototype.wakeLock;",
    };

    static async followGranted(session) {
        await session.stepOnLine("taken", "The wake lock check saw the lock taken.", { since: 0 });
        let since = session.log.length;
        const other = await session.send("Target.createTarget", { url: "about:blank" }, null);
        await session.send("Target.activateTarget", { targetId: other.targetId }, null);
        await session.stepOnLine("released when hidden", "The wake lock check saw the lock released.", { since });
        since = session.log.length;
        await session.send("Target.activateTarget", { targetId: session.pageTarget }, null);
        await session.send("Page.bringToFront");
        await session.stepOnLine("taken when shown", "The wake lock check saw the lock taken.", { since });
        since = session.log.length;
        await session.pressSpace();
        await session.stepOnLine("released when the app lets the screen sleep", "The wake lock check saw the lock released.", { since });
    }

    static async followRefused(session) {
        await session.stepOnLine("warned", 'instead of the "window.keepScreenOn" of "haylen.json"', { since: 0 });
        const since = session.log.length;
        await session.pressSpace();
        await session.stepOnLine("runs on", "The wake lock check lets the screen sleep.", { since });
    }

    static async run([port, url, mode]) {
        const session = await DevtoolsSession.attach(port);
        await session.addScript(WakeLockCheck.kWatch[mode]);
        await session.navigate(url);

        if (await session.stepOnLine("ready", "The wake lock check is ready", { seconds: 60 })) {
            if (mode === "granted") {
                await WakeLockCheck.followGranted(session);
            } else {
                await WakeLockCheck.followRefused(session);
            }
        }

        DevtoolsSession.print(session.report());
    }
}

await WakeLockCheck.run(process.argv.slice(2));
