// Plays one match between a native app and a page over the data channels of WebRTC: it starts the headless player with the app of the check as the host, opens the page of the same app in a headless browser over its debugging protocol as the guest, follows the logs of both and prints what happened as JSON. Each side sends the other one ordered messages, messages that may be lost and the largest message, and the page leaves once both took everything.
// Run it with Node: `node web-rtc-check.mjs <debugging port> <page address> <headless player> <app folder> <page|native>`, where the last argument names the side that connects.
import { spawn } from "node:child_process";
import { createInterface } from "node:readline";
import { DevtoolsSession } from "./support/devtools-session.mjs";

class WebRtcCheck {
    // The frames after which the headless player gives up, three minutes at 60 frames per second, which leave the page its time to load.
    static kFrames = 10800;
    // The seconds that a side has for each step of the match.
    static kSeconds = 60;
    static kNative = "The native app: ";

    constructor(session, player, app, connecting) {
        this.session = session;
        this.connecting = connecting;
        this.player = spawn(player, [app, "--frames", String(WebRtcCheck.kFrames), "--", "host", connecting === "native" ? "connects" : "answers"]);
        this.ended = new Promise((resolve) => {
            this.player.on("error", (error) => resolve(error.message));
            this.player.on("close", (status, signal) => resolve(status ?? signal));
        });
        // The lines of the native app join the log of the page, so a wait finds them and a failed check shows both.
        for (const output of [this.player.stdout, this.player.stderr]) {
            createInterface({ input: output }).on("line", (line) => session.heard({ type: "log", args: [{ value: WebRtcCheck.kNative + line }] }));
        }
    }

    // Opens the page with the port that the native app waits on.
    async openPage(url) {
        const line = this.session.log.find((text) => text.includes("The WebRTC check waits on port"));
        const port = line.match(/port (\d+)/)[1];
        const address = new URL(url);
        for (const argument of ["guest", this.connecting === "page" ? "connects" : "answers", port]) {
            address.searchParams.append("argument", argument);
        }

        await this.session.navigate(address.href);
    }

    // Waits for a line that one side logged, the native app or the page.
    async sideLogged(name, text, native) {
        const wanted = (line) => line.startsWith(WebRtcCheck.kNative) === native && line.includes(text);
        const deadline = Date.now() + WebRtcCheck.kSeconds * 1000;
        while (!this.session.log.some(wanted) && !this.session.failure && Date.now() < deadline) {
            await DevtoolsSession.pause(100);
        }

        return this.session.step(name, this.session.log.some(wanted));
    }

    async play(url) {
        if (!(await this.sideLogged("waited for the page", "The WebRTC check waits on port", true))) {
            return;
        }

        await this.openPage(url);
        const reached =
            (await this.sideLogged("reached the page", "The WebRTC check took everything", false)) &&
            (await this.sideLogged("reached the native app", "The WebRTC check took everything", true)) &&
            (await this.sideLogged("heard the page leave", "The WebRTC check heard the page leave", true));
        if (!reached) {
            return;
        }

        const status = await this.ended;
        if (status !== 0) {
            this.session.fail(`The native app ended with "${status}".`);
        }
    }

    static async run([port, url, player, app, connecting]) {
        const session = await DevtoolsSession.attach(port);
        const check = new WebRtcCheck(session, player, app, connecting);
        session.onStall = () => check.finish();
        await check.play(url);
        check.finish();
    }

    finish() {
        this.player.kill();
        DevtoolsSession.print(this.session.report());
    }
}

await WebRtcCheck.run(process.argv.slice(2));
