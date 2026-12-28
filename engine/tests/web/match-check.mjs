// Plays one match between a native app and a page over WebRTC or WebTransport: it starts the headless player with the app of the check as the host, opens the page of the same app in a headless browser over its debugging protocol as the guest, follows the logs of both and prints what happened as JSON. Each side sends the other one messages on every channel and the largest message, and the page leaves once both took everything.
// Run it with Node: `node match-check.mjs <debugging port> <page address> <headless player> <app folder> <web-rtc|web-transport> <page|native>`, where the last two arguments name the link of the match and the side that connects.
import { spawn } from "node:child_process";
import { createInterface } from "node:readline";
import { DevtoolsSession } from "./support/devtools-session.mjs";

class MatchCheck {
    // The frames after which the headless player gives up, three minutes at 60 frames per second, which leave the page its time to load.
    static kFrames = 10800;
    // The seconds that a side has for each step of the match.
    static kSeconds = 60;
    static kNative = "The native app: ";
    static kWaits = "The match check waits at ";
    // The delay in milliseconds that the browser gives each packet of the page. A browser counts a round trip in whole milliseconds, and one between two programs of this machine may take less than one, which it tells as 0.
    static kDelay = 10;

    constructor(session, player, app, link, connecting) {
        this.session = session;
        this.link = link;
        this.connecting = connecting;
        this.player = spawn(player, [app, "--frames", String(MatchCheck.kFrames), "--", "host", link, connecting === "native" ? "connects" : "answers"]);
        this.ended = new Promise((resolve) => {
            this.player.on("error", (error) => resolve(error.message));
            this.player.on("close", (status, signal) => resolve(status ?? signal));
        });
        // The lines of the native app join the log of the page, so a wait finds them and a failed check shows both.
        for (const output of [this.player.stdout, this.player.stderr]) {
            createInterface({ input: output }).on("line", (line) => session.heard({ type: "log", args: [{ value: MatchCheck.kNative + line }] }));
        }
    }

    // Opens the page with the address of the match that the native app waits at.
    async openPage(url) {
        const line = this.session.log.find((text) => text.includes(MatchCheck.kWaits));
        const match = line.slice(line.indexOf(MatchCheck.kWaits) + MatchCheck.kWaits.length).trim().split(" ");
        const address = new URL(url);
        for (const argument of ["guest", this.link, this.connecting === "page" ? "connects" : "answers", ...match]) {
            address.searchParams.append("argument", argument);
        }

        await this.session.send("Network.enable");
        await this.session.send("Network.emulateNetworkConditions", { offline: false, latency: MatchCheck.kDelay, downloadThroughput: -1, uploadThroughput: -1 });
        await this.session.navigate(address.href);
    }

    // Waits for a line that one side logged, the native app or the page.
    async sideLogged(name, text, native) {
        const wanted = (line) => line.startsWith(MatchCheck.kNative) === native && line.includes(text);
        const deadline = Date.now() + MatchCheck.kSeconds * 1000;
        while (!this.session.log.some(wanted) && !this.session.failure && Date.now() < deadline) {
            await DevtoolsSession.pause(100);
        }

        return this.session.step(name, this.session.log.some(wanted));
    }

    async play(url) {
        if (!(await this.sideLogged("waited for the page", MatchCheck.kWaits, true))) {
            return;
        }

        await this.openPage(url);
        const reached =
            (await this.sideLogged("reached the page", "The match check took everything", false)) &&
            (await this.sideLogged("reached the native app", "The match check took everything", true)) &&
            (await this.sideLogged("heard the page leave", "The match check heard the page leave", true));
        if (!reached) {
            return;
        }

        const status = await this.ended;
        if (status !== 0) {
            this.session.fail(`The native app ended with "${status}".`);
        }
    }

    static async run([port, url, player, app, link, connecting]) {
        const session = await DevtoolsSession.attach(port);
        const check = new MatchCheck(session, player, app, link, connecting);
        session.onStall = () => check.finish();
        await check.play(url);
        check.finish();
    }

    finish() {
        this.player.kill();
        DevtoolsSession.print(this.session.report());
    }
}

await MatchCheck.run(process.argv.slice(2));
