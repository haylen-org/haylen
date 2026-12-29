// Opens the page of the audio route check in a headless browser over its debugging protocol, gives the audio contexts of the page the speakers that the driver names, changes them the way a browser reports speakers that the person plugs in, and follows the log of the page, then prints what happened as JSON. The mix of the app must take the layout of the speakers of the page, rounded down to a layout of the mixer, the page must hand the destination of its context the channels of the output, and the app must hear a route change at every change of the devices, even one that leaves the same speakers, and none for the first speakers that the page learns.
// Run it with Node: `node audio-route-check.mjs <debugging port> <page address>`.
import { DevtoolsSession } from "./support/devtools-session.mjs";

class AudioRouteCheck {
    // The destination of every context of the page has the speakers of `haylenSpeakers` and keeps the channels that the page hands it in `haylenDestinationChannels`, since the browser of the check has only the two channels of its fake audio device.
    static kSpeakers = `
        window.haylenSpeakers = 6;
        window.haylenDestinationChannels = 0;
        Object.defineProperty(AudioDestinationNode.prototype, "maxChannelCount", { configurable: true, get: () => window.haylenSpeakers });
        Object.defineProperty(AudioDestinationNode.prototype, "channelCount", { configurable: true, get: () => window.haylenDestinationChannels, set: (value) => { window.haylenDestinationChannels = value; } });
    `;

    // The channels of the destination once the processor of the output that plays every speaker connected, which happens once its module loaded, or what the destination holds after ten seconds.
    static kDestinationChannels = `new Promise((resolve) => {
        const end = performance.now() + 10000;
        const check = () => (window.haylenDestinationChannels === 6 || performance.now() > end ? resolve(window.haylenDestinationChannels) : setTimeout(check, 50));
        check();
    })`;

    // Whether every audio context of the page runs with no change on its way within ten seconds.
    static kPlays = `new Promise((resolve) => {
        const end = performance.now() + 10000;
        const plays = () => [...Module.haylenPage.audio.contexts.values()].every((shared) => shared.change === null && shared.context.state === "running");
        const check = () => (plays() || performance.now() > end ? resolve(plays()) : setTimeout(check, 50));
        check();
    })`;

    // The audio session of the page, as Safari offers it, whose interruptions the driver starts and ends or a context that plays again ends, unless a call keeps the sound, which holds the promise of the context back, since the browser of the check has none.
    static kSession = `{
        class AudioSessionOfTheCheck extends EventTarget {
            type = "auto";
            state = "active";
            call = false;

            become(state) {
                this.state = state;
                this.dispatchEvent(new Event("statechange"));
            }
        }
        const session = new AudioSessionOfTheCheck();
        Object.defineProperty(navigator, "audioSession", { configurable: true, value: session });
        const resume = AudioContext.prototype.resume;
        AudioContext.prototype.resume = function () {
            if (session.state === "interrupted" && session.call) {
                return new Promise(() => {});
            }
            if (session.state === "interrupted") {
                session.become("active");
            }
            return resume.call(this);
        };
    }`;

    // Holds the thread of the engine for a frame of 100 ms, far longer than the queue of an app with short frames, and answers how much sound waits once the thread mixed again.
    static kLongFrame = `new Promise((resolve) => {
        const end = performance.now() + 100;
        while (performance.now() < end) {}
        setTimeout(() => resolve(Module.haylenRuntime.mixer.stats().bufferedMilliseconds), 100);
    })`;

    // The rule of Safari for a page that a person touched before: a resume from outside of an input waits, and one from an input runs the context and settles every one that waits. The context of the page suspends as it does before the first tap.
    static kHeldResume = `{
        const waiting = [];
        const resume = AudioContext.prototype.resume;
        AudioContext.prototype.resume = function () {
            if (window.event?.type !== "keydown") {
                return new Promise((resolve) => waiting.push(resolve));
            }
            return resume.call(this).then(() => waiting.splice(0).forEach((settle) => settle()));
        };
        const audio = Module.haylenPage.audio;
        const [shared] = [...audio.outputs.values()].map((output) => output.shared);
        shared.context.suspend().then(() => audio.settle(shared)).then(() => shared.change !== null);
    }`;

    static kRouteChanged = "The audio route check heard a route change.";

    // The steps after the first layout, each a change of the devices of the page with the speakers that it leaves and the layout that the mix takes for them, or none when the mix keeps its layout.
    static kSteps = [
        ["follows speakers that the person plugs in", 8, "surround71"],
        ["rounds the speakers down to a layout of the mixer", 3, "stereo"],
        ["tells headphones of the same speakers", 2, null],
    ];

    static async run([port, url]) {
        const session = await DevtoolsSession.attach(port);
        await session.send("Emulation.setFocusEmulationEnabled", { enabled: true });
        await session.addScript(AudioRouteCheck.kSpeakers);
        await session.addScript(AudioRouteCheck.kSession);
        await session.navigate(url);

        if (!(await session.stepOnLine("ready", "The audio route check is ready", { seconds: 60 }))) {
            DevtoolsSession.print(session.report());
        }

        if (!(await session.stepOnLine("plays the speakers of the page", "The audio route check plays in surround51."))) {
            DevtoolsSession.print(session.report());
        }

        session.step("hands the destination the channels of the output", (await session.evaluate(AudioRouteCheck.kDestinationChannels, { awaitPromise: true, seconds: 10 })) === 6);
        for (const [name, speakers, kind] of AudioRouteCheck.kSteps) {
            const since = session.log.length;
            await session.evaluate(`window.haylenSpeakers = ${speakers}; navigator.mediaDevices.dispatchEvent(new Event("devicechange"));`);
            if (!(await session.stepOnLine(name, AudioRouteCheck.kRouteChanged, { since }))) {
                break;
            }

            if (kind !== null && !(await session.stepOnLine(`${name} in its layout`, `The audio route check plays in ${kind}.`, { since }))) {
                break;
            }

            // The app hears the changes in their order, so a change for the speakers that the page had at first would lie before the first change of the person.
            if (speakers === AudioRouteCheck.kSteps[0][1]) {
                session.step("tells no route change for the first speakers", session.log.filter((line) => line.includes(AudioRouteCheck.kRouteChanged)).length === 1);
            }
        }

        await AudioRouteCheck.followSession(session);
        await AudioRouteCheck.followLongFrames(session);
        await AudioRouteCheck.followHeldResume(session);
        DevtoolsSession.print(session.report());
    }

    // The next key must start the sound that waits, whose context the page asked for before.
    static async followHeldResume(session) {
        session.step("waits for a resume that the browser holds back", await session.evaluate(AudioRouteCheck.kHeldResume, { awaitPromise: true, seconds: 5 }));
        await session.pressLetter("q");
        session.step("starts the sound that waits at a key", await session.evaluate(AudioRouteCheck.kPlays, { awaitPromise: true, seconds: 10 }));
    }

    // The sound plays by now, which the keys of the steps before started. The engine mixes on the page or in the worker of the Worker mode, whose long frame must leave a queue that outlasts the next one.
    static async followLongFrames(session) {
        for (const sessionId of [session.sessionId, ...session.workers]) {
            if (await session.evaluate("globalThis.Module?.haylenRuntime !== undefined", { sessionId })) {
                session.step("queues more sound than a long frame takes", (await session.evaluate(AudioRouteCheck.kLongFrame, { awaitPromise: true, sessionId, seconds: 5 })) > 100);
            }
        }
    }

    // Whether the audio session of the page takes the type within the seconds, which the Worker mode sets through a message.
    static takes(session, type) {
        const wait = `new Promise((resolve) => {
            const end = performance.now() + 10000;
            const check = () => (navigator.audioSession.type === "${type}" || performance.now() > end ? resolve(navigator.audioSession.type) : setTimeout(check, 50));
            check();
        })`;
        return session.evaluate(wait, { awaitPromise: true, seconds: 15 }).then((found) => found === type);
    }

    // An app that plays nothing keeps the session that lets other apps play, a request of the app changes it, and an interruption of the browser reaches the app once as it begins and once as it ends, also when only the next key of the person ends it.
    static async followSession(session) {
        if (!session.step("plays along with other apps", await AudioRouteCheck.takes(session, "ambient"))) {
            return;
        }

        const key = { code: "Space", key: " ", windowsVirtualKeyCode: 32 };
        await session.send("Input.dispatchKeyEvent", { type: "keyDown", ...key });
        await session.send("Input.dispatchKeyEvent", { type: "keyUp", ...key });
        if (!session.step("takes the session of a music player", await AudioRouteCheck.takes(session, "playback"))) {
            return;
        }

        for (const [name, state, line] of [["hears an interruption", "interrupted", "heard an interruption."], ["hears its end", "active", "heard the end of the interruption."]]) {
            const since = session.log.length;
            await session.evaluate(`navigator.audioSession.become("${state}")`);
            if (!(await session.stepOnLine(name, `The audio route check ${line}`, { since }))) {
                return;
            }
        }

        // The sound of the app plays again before the browser takes it once more, so only the key of the person asks for it, and the key comes once the app heard the interruption.
        if (!session.step("plays again after the interruption", await session.evaluate(AudioRouteCheck.kPlays, { awaitPromise: true, seconds: 10 }))) {
            return;
        }

        let since = session.log.length;
        await session.evaluate('navigator.audioSession.become("interrupted")');
        if (!(await session.stepOnLine("hears another interruption", "The audio route check heard an interruption.", { since }))) {
            return;
        }

        since = session.log.length;
        await session.pressLetter("q");
        if (!(await session.stepOnLine("ends an interruption that the browser never ends at a key", "The audio route check heard the end of the interruption.", { since }))) {
            return;
        }

        // The app asks for the sound of the interruptions from now on without a key, as a player does at the play of the controls of the system.
        for (const [name, call, answer] of [["refuses the sound that a call keeps", true, "heard \"denied\"."], ["gives the sound back to an app that asks", false, "got it back."]]) {
            if (!session.step(`plays before it ${name}`, await session.evaluate(AudioRouteCheck.kPlays, { awaitPromise: true, seconds: 10 }))) {
                return;
            }

            since = session.log.length;
            await session.evaluate(`navigator.audioSession.call = ${call}; navigator.audioSession.become("interrupted")`);
            if (!(await session.stepOnLine(name, `The audio route check asked for the sound and ${answer}`, { since }))) {
                return;
            }

            await session.evaluate('navigator.audioSession.become("active")');
        }
    }
}

await AudioRouteCheck.run(process.argv.slice(2));
