// Opens the page of the XR check in a headless browser over its debugging protocol, gives the page a WebXR whose headset the driver moves, presses, hides and takes off the way a browser reports it, and follows the log of the page, then prints what happened as JSON. The app must hear which modes the headset runs, get no session without an input of the person and get one after a key, in the space that it asked for. Then it must draw both eyes, follow the head and the trigger of the controller, whose motor it runs, keep running while the headset hides the session, hear the end that the person gives it and open another one. With "unsupported" the page has the same headset, but draws through WebGPU in a browser without the binding of WebXR and WebGPU or runs the app in the Worker mode, so the app must hear why the page runs no session.
// Run it with Node: `node xr-check.mjs <debugging port> <page address> <headset|unsupported> [reason]`.
import { DevtoolsSession } from "./support/devtools-session.mjs";
import { FakeHeadset } from "./support/fake-headset.mjs";

class XrCheck {
    constructor(session) {
        this.session = session;
    }

    // Runs an action of the headset and records whether the app logged the line after it.
    async act(name, action, line) {
        const since = this.session.log.length;
        await this.session.evaluate(action);
        return this.session.stepOnLine(name, line, { since });
    }

    async open(name) {
        const since = this.session.log.length;
        await this.session.pressLetter("v");
        return this.session.stepOnLine(name, 'The session asked for after a key of the person runs on "webXr" in the space "localFloor".', { since });
    }

    // The app clears its views to green, so the middle of each eye is green once the app drew it.
    static isGreen([red, green, blue]) {
        return green > red + 60 && green > blue + 60;
    }

    async followHeadset() {
        const session = this.session;
        if (!(await session.stepOnLine("told the mode that the headset runs", 'The mode "immersiveVr" is "prompt".', { since: 0, seconds: 60 }))) {
            return;
        }

        await session.stepOnLine("told the mode that the headset lacks", 'The mode "immersiveAr" is "unsupported".', { since: 0 });
        await session.stepOnLine("refused a session without an input of the person", 'The session asked for without an input of the person failed with the code "denied"', { since: 0 });

        const since = session.log.length;
        if (!(await this.open("opened a session after a key"))) {
            return;
        }

        const asked = await session.evaluate("haylenHeadset.asked");
        session.step("asked the browser for the space of the session", asked.mode === "immersive-vr" && asked.requiredFeatures.join() === "local-floor");
        await session.stepOnLine("took the views of both eyes", "The head is at 0.5, 1.6, 0.3 with 2 views of 256 by 256 pixels.", { since });
        const eyes = await session.evaluate("haylenHeadset.readEyes()", { awaitPromise: true, seconds: 10 });
        session.step("drew both eyes", eyes?.length === 2 && eyes.every(XrCheck.isGreen));
        await this.act("followed the head", "haylenHeadset.head = { x: 0.9, y: 1.7, z: 0.3 };", "The head is at 0.9, 1.7, 0.3 with 2 views");
        await this.act("heard the trigger of the controller", "haylenHeadset.press(true);", 'The trigger of the "right" hand of the controller "haylen-controller" is pressed.');
        session.step("ran the motor of the controller", (await session.evaluate("haylenHeadset.pulses")) === 1);
        await this.act("ran on while the headset hid the session", 'haylenHeadset.press(false); haylenHeadset.show("hidden");', 'The session of the mode "immersiveVr" is "running".');
        await this.act("showed the session again", 'haylenHeadset.show("visible");', 'The session of the mode "immersiveVr" is "focused".');
        await this.act("heard the end that the person gave the session", "haylenHeadset.session.end();", 'The session of the mode "immersiveVr" is "ended".');
        await this.open("opened another session");
    }

    // The reason is a part of the sentence that the app hears for the mode that the headset would run.
    async followRefusal(reason) {
        const session = this.session;
        const since = { since: 0, seconds: 60 };
        if (!(await session.stepOnLine("told that the page runs no session", 'The mode "immersiveVr" is "unsupported".', since))) {
            return;
        }

        const line = session.log.find((entry) => entry.includes('The mode "immersiveVr" is "unsupported".'));
        session.step("told the reason", line.includes(reason));
        await session.stepOnLine("refused a session", 'The session asked for without an input of the person failed with the code "unsupported"', since);
    }

    static async run([port, url, mode, reason]) {
        const session = await DevtoolsSession.attach(port);
        await session.addScript(FakeHeadset.source());
        await session.navigate(url);
        const check = new XrCheck(session);
        if (mode === "headset") {
            await check.followHeadset();
        } else {
            await check.followRefusal(reason);
        }

        DevtoolsSession.print(session.report());
    }
}

await XrCheck.run(process.argv.slice(2));
