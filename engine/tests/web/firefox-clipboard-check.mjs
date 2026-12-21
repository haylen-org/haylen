// Opens the page of the clipboard check in a headless Firefox over WebDriver BiDi, whose own rules decide when a page writes the clipboard, then prints what happened as JSON. The app writes the clipboard once on its own as it starts, which Firefox must refuse, and once more when a finger taps or the mouse clicks its copy button, which must reach the clipboard. Then the app stops with an error, and the copy button of its error screen must put the report on the clipboard too. The check reads the line of the app and finds its buttons through the mirror of the UI for screen readers, which names each element where the app draws it. The page address may name the Worker mode with `hosting=worker`, whose page writes the clipboard once the worker asks. With "touch" a finger presses the buttons, and with "mouse" the mouse.
// Run it with Node: `node firefox-clipboard-check.mjs <WebDriver BiDi address> <page address> <touch|mouse>`.
import { BidiSession } from "./support/bidi-session.mjs";

class FirefoxClipboardCheck {
    // How long the app takes to start, and how long a press takes to settle a write or to show what it changes.
    static kStartSeconds = 60;
    static kSettleSeconds = 10;
    // The pause between the press and the release of a tap or a click, longer than a frame.
    static kPressMilliseconds = 60;

    constructor(session, pointerType) {
        this.session = session;
        this.pointerType = pointerType;
    }

    // The middle of the element of the mirror whose name is the label, or null while none is, where a button names itself by its label and a text by its own text.
    static find(label) {
        return `(() => {
            const named = (each) => each.getAttribute("aria-label") ?? (each.firstChild && each.firstChild.nodeType === Node.TEXT_NODE ? each.firstChild.data : "");
            const element = [...document.querySelectorAll("#haylen-accessibility *")].find((each) => named(each) === ${JSON.stringify(label)});
            if (!element) {
                return null;
            }

            const box = element.getBoundingClientRect();
            return { x: box.left + box.width / 2, y: box.top + box.height / 2 };
        })()`;
    }

    shows(label, seconds = FirefoxClipboardCheck.kSettleSeconds) {
        return this.session.waitFor(FirefoxClipboardCheck.find(label), seconds);
    }

    // Presses the element of the label, through the canvas under it, since the mirror takes no input of its own, and waits for the element of the answer.
    async press(label, answer) {
        const point = await this.shows(label);
        if (point === null) {
            return false;
        }

        await this.session.press(point, this.pointerType, FirefoxClipboardCheck.kPressMilliseconds);
        return (await this.shows(answer)) !== null;
    }

    async follow() {
        const session = this.session;
        const tapped = this.pointerType === "touch";
        if (!session.step("ready", (await this.shows("Copy", FirefoxClipboardCheck.kStartSeconds)) !== null)) {
            return;
        }

        if (!session.step("refused without an input of the person", (await this.shows('The write of "start" failed with "denied".')) !== null)) {
            return;
        }

        if (!session.step(tapped ? "copied by a tap" : "copied by a click", await this.press("Copy", 'The write of "button" reached the clipboard.'))) {
            return;
        }

        if (!session.step("stopped", await this.press("Stop the app", "Copy report"))) {
            return;
        }

        session.step(tapped ? "copied the report by a tap" : "copied the report by a click", await this.press("Copy report", "Report copied"));
    }

    static async run([address, url, mode]) {
        const session = await BidiSession.attach(address);
        const touch = mode === "touch";
        if (touch) {
            await session.setViewport(1024, 768, 2);
        } else {
            await session.setViewport(1280, 800, 2);
        }

        await session.navigate(url);
        await new FirefoxClipboardCheck(session, touch ? "touch" : "mouse").follow();
        BidiSession.print(session.report());
    }
}

await FirefoxClipboardCheck.run(process.argv.slice(2));
