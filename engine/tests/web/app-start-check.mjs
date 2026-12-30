// Opens the page of an app in a headless browser over its debugging protocol and follows its start, then prints what happened as JSON: the graphics API that the app logged it draws through, whether the splash ended, which it does only after the first complete frame of the app, the failure that the splash shows, the errors that the page threw, every line of its console with its level, the status of an app that quit, every state that the splash went through, the variables of the splash with the style sheets that declare them and when each file of the page downloaded. The check ends at the first error, once the app quit, once the app drew its first frames for a few more seconds without one, or with "untilQuit" only once it quit, or once the seconds pass.
// Run it with Node: `node app-start-check.mjs <debugging port> <page address> <seconds> [untilQuit]`.
import { DevtoolsSession } from "./support/devtools-session.mjs";
import { DriverReport } from "./support/driver-report.mjs";

class AppStartCheck {
    // The app goes on drawing for these seconds after its first complete frame, so an error of its first frames still reaches the report.
    static kSettleSeconds = 3;
    static kDrawsThrough = /The app draws through "([^"]+)"\./;
    // The engine writes every line as its time and its level in brackets before its message, and the page prints its warnings and errors alike as errors of the console, so a line of the engine takes its own level and any other line the type of its console call.
    static kEngineLine = /^\[[^\]]+\] \[(\w+)\] /;
    // This script runs in the page before any of its own and records every state of the splash as it changes: the text of the percentage, whether the content of the splash still waits to show, whether the splash ended, whether its logo shows, how many images it shows and whether its bar shows. The page keeps the timing of every file it downloads, more than the browser keeps by default.
    static kSplashRecorder = `(() => {
        const states = [];
        globalThis.splashStates = states;
        performance.setResourceTimingBufferSize(100000);
        const shown = (element) => element !== null && !element.hidden && getComputedStyle(element).display !== "none";
        const record = () => {
            const splash = document.getElementById("splash");
            if (splash === null) {
                return;
            }

            const logo = document.getElementById("splash-logo");
            const state = {
                percent: document.getElementById("splash-percent")?.textContent ?? null,
                starting: splash.classList.contains("starting"),
                ended: splash.classList.contains("hidden"),
                logo: logo === null ? null : shown(logo) && logo.complete !== false && logo.naturalWidth !== 0,
                images: [...splash.querySelectorAll("img, svg")].filter(shown).length,
                bar: shown(document.getElementById("splash-progress")),
            };
            const last = states[states.length - 1];
            if (last === undefined || JSON.stringify(last) !== JSON.stringify(state)) {
                states.push(state);
            }
        };
        new MutationObserver(record).observe(document, { subtree: true, childList: true, characterData: true, attributes: true });
    })();`;
    // The splash of the page fades out once the app drew its first complete frame, and shows the failure of a start that never got that far.
    static kSplashState = `JSON.stringify({
        ended: document.getElementById("splash")?.classList.contains("hidden") ?? false,
        failed: document.getElementById("splash")?.classList.contains("failed") ?? false,
        status: document.getElementById("splash-status")?.textContent ?? "",
        details: document.getElementById("splash-details")?.textContent ?? "",
    })`;
    // The custom properties of the splash that each style sheet of the page declares, by the path of the sheet, and when each file of the page downloaded.
    static kLoading = `JSON.stringify({
        splash: globalThis.splashStates ?? [],
        variables: [...document.styleSheets].flatMap((sheet) => [...sheet.cssRules].flatMap((rule) => [...(rule.style ?? [])].filter((name) => name.startsWith("--splash-")).map((name) => ({ sheet: sheet.href ? new URL(sheet.href).pathname : "", rule: rule.selectorText, name })))),
        resources: performance.getEntriesByType("resource").map((entry) => ({ url: entry.name, start: entry.startTime, end: entry.responseEnd })),
    })`;

    // Once the page set up its options, this script records the status of the app that ends through the callback "onStopped", which keeps calling the callback of the page.
    static kStopRecorder = `(() => {
        const options = globalThis.Module?.haylen;
        if (options === undefined || globalThis.stopRecorded) {
            return globalThis.stopRecorded === true;
        }
        const page = options.onStopped;
        options.onStopped = (stopped) => {
            globalThis.appStopped = stopped;
            if (typeof page === "function") {
                page(stopped);
            }
        };
        globalThis.stopRecorded = true;
        return true;
    })()`;
    static kStopped = `JSON.stringify(globalThis.appStopped ?? null)`;

    constructor(session) {
        this.session = session;
        this.result = { drawsThrough: null, firstFrame: false, splashFailure: null, stopped: null, exceptions: session.exceptions, log: [], splash: [], variables: [], resources: [], expired: false, stalled: null };
        session.listen("console", (entry) => this.heard(entry));
        session.onStall = () => {
            this.result.stalled = session.stalled;
            this.report();
        };
    }

    heard(entry) {
        const level = entry.text.match(AppStartCheck.kEngineLine)?.[1] ?? entry.type;
        this.result.log.push({ level, text: entry.text });
        const drawn = entry.text.match(AppStartCheck.kDrawsThrough);
        if (drawn && this.result.drawsThrough === null) {
            this.result.drawsThrough = drawn[1];
        }
    }

    failed() {
        return this.result.exceptions.length > 0 || this.result.log.some((entry) => entry.level === "error");
    }

    async follow(seconds, untilQuit) {
        const result = this.result;
        const deadline = Date.now() + seconds * 1000;
        let settled = null;
        for (;;) {
            if (this.failed()) {
                return;
            }

            await this.session.evaluate(AppStartCheck.kStopRecorder);
            result.stopped = JSON.parse((await this.session.evaluate(AppStartCheck.kStopped)) ?? "null");
            if (result.stopped !== null || (settled !== null && Date.now() > settled)) {
                return;
            }

            if (Date.now() > deadline) {
                result.expired = true;
                return;
            }

            const state = JSON.parse((await this.session.evaluate(AppStartCheck.kSplashState)) ?? "{}");
            if (state.failed) {
                result.splashFailure = { status: state.status, details: state.details };
                return;
            }

            if (state.ended && result.drawsThrough !== null && !result.firstFrame) {
                result.firstFrame = true;
                settled = untilQuit ? null : Date.now() + AppStartCheck.kSettleSeconds * 1000;
            }

            await DevtoolsSession.pause(250);
        }
    }

    report() {
        DriverReport.print(this.result);
    }

    static async run([port, url, seconds, mode]) {
        const session = await DevtoolsSession.attach(port);
        const check = new AppStartCheck(session);
        await session.addScript(AppStartCheck.kSplashRecorder);
        await session.navigate(url);
        await check.follow(Number(seconds), mode === "untilQuit");
        Object.assign(check.result, JSON.parse((await session.evaluate(AppStartCheck.kLoading)) ?? "{}"));
        check.report();
    }
}

await AppStartCheck.run(process.argv.slice(2));
