import { mkdirSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { DevtoolsSession } from "../../web/support/devtools-session.mjs";

// The page of an app that a UI test of the web drives, which each test gets as its argument. The GUIs of the app expose their components through the accessibility tree of the page, which the browser gives screen readers, each element named by the text it shows, and the tests press the mouse and the keys through the debugging protocol of the browser, which reach the page as the input of a person does.
export class AppPage {
    // The bound of every wait of a test, and the pause between two looks at the page.
    static kWaitSeconds = 60;
    static kPollMilliseconds = 250;
    // The time that the mouse rests between its moves and its presses, longer than a frame, so the app reads each one in a frame of its own.
    static kStepMilliseconds = 50;
    // The window that the page opens in, at one pixel of the screen for each pixel of the page.
    static kWindow = { width: 1280, height: 800, deviceScaleFactor: 1, mobile: false };
    // How far one notch of a mouse wheel scrolls a page, in its pixels.
    static kWheelNotch = 120;
    // The keys that write no letter or digit, with the code of their place on the keyboard, the number that pages know them by and the text that they type.
    static kKeys = {
        Backspace: { keyCode: 8 },
        Tab: { keyCode: 9 },
        Enter: { keyCode: 13, text: "\r" },
        Escape: { keyCode: 27 },
        " ": { code: "Space", keyCode: 32, text: " " },
        End: { keyCode: 35 },
        Home: { keyCode: 36 },
        ArrowLeft: { keyCode: 37 },
        ArrowUp: { keyCode: 38 },
        ArrowRight: { keyCode: 39 },
        ArrowDown: { keyCode: 40 },
    };
    // The keys that a person holds while pressing another one, as the bits of the debugging protocol.
    static kModifiers = { Alt: 1, Control: 2, Meta: 4, Shift: 8 };
    // The place of the element that a node of the accessibility tree describes, where the text of an element has the place of the element itself.
    static kPlace = "function () { const element = this.nodeType === Node.TEXT_NODE ? this.parentElement : this; const box = element.getBoundingClientRect(); return { x: box.left + box.width / 2, y: box.top + box.height / 2 }; }";

    // Whether the splash of the page gave way to the app, which takes no press under it, and whether it faded out whole, so the page shows nothing but the app. The splash gives way only once the app drew its first complete frame.
    static kShowsApp = "document.getElementById('splash')?.classList.contains('hidden') ?? true";
    static kShowsAppAlone = "(() => { const splash = document.getElementById('splash'); return splash === null || (splash.classList.contains('hidden') && Number(getComputedStyle(splash).opacity) === 0); })()";

    // Why the app never started, as the splash tells it, or an empty text.
    static kFailure = "document.getElementById('splash')?.classList.contains('failed') ? [document.getElementById('splash-status')?.textContent, document.getElementById('splash-details')?.textContent].filter(Boolean).join(' ') : ''";

    // Keeps the function that the page gives the Launch Handler API, which the browser hands the files that open an installed web app.
    static kKeepFileConsumer = "if (window.LaunchQueue !== undefined) { const give = LaunchQueue.prototype.setConsumer; LaunchQueue.prototype.setConsumer = function (consumer) { window.haylenFileConsumer = consumer; give.call(this, consumer); }; }";

    constructor(session, output) {
        this.session = session;
        this.output = output;
        this.launch = null;
        this.beside = [];
    }

    // Opens the page of the app with its launch arguments in a tab of its own.
    static async open(port, address, launchArguments, output) {
        const session = await DevtoolsSession.open(port);
        const page = new AppPage(session, output);
        page.launch = [port, address, launchArguments, output];
        await session.send("Runtime.enable");
        await session.send("Page.enable");
        await session.send("Accessibility.enable");
        await session.send("Page.bringToFront");
        await session.send("Emulation.setDeviceMetricsOverride", AppPage.kWindow);
        await session.addScript(AppPage.kKeepFileConsumer);
        const query = launchArguments.map((argument) => `argument=${encodeURIComponent(argument)}`).join("&");
        await session.navigate(query === "" ? address : `${address}?${query}`);
        return page;
    }

    // Opens the app with the same launch arguments in one more tab, such as for the second player of a match, and returns its page, which closes with this one. Every page then plays and holds the focus as the one tab that a person looks at does.
    async openBeside() {
        await this.holdFocus();
        const other = await AppPage.open(...this.launch);
        other.session.onStall = this.session.onStall;
        this.beside.push(other);
        await other.holdFocus();
        return other;
    }

    holdFocus() {
        return this.session.send("Emulation.setFocusEmulationEnabled", { enabled: true });
    }

    async close() {
        for (const page of [...this.beside, this]) {
            await page.session.close();
        }
    }

    // A name as the browser reads it, which turns every run of spaces of a text into one.
    static normalize(name) {
        return name.replace(/\s+/g, " ").trim();
    }

    // The elements of the page that have a name, in the order that a screen reader reads them, each with the text that it holds, such as the one of a field, or an empty one.
    async elements() {
        const { nodes = [] } = await this.session.send("Accessibility.getFullAXTree");
        const named = nodes.filter((node) => !node.ignored && node.backendDOMNodeId !== undefined && (node.name?.value ?? "") !== "");
        return named.map((node) => ({ id: node.backendDOMNodeId, role: node.role?.value ?? "", name: AppPage.normalize(node.name.value), value: String(node.value?.value ?? "") }));
    }

    // The first element of the page whose name is the text, or null.
    async element(name) {
        const wanted = AppPage.normalize(name);
        return (await this.elements()).find((element) => element.name === wanted) ?? null;
    }

    // The names of the elements of the page with the texts that they hold, so a wait that fails tells what the page showed.
    async describe() {
        const names = [...new Set((await this.elements()).map((element) => (element.value === "" ? `"${element.name}"` : `"${element.name}" with "${element.value}"`)))];
        return names.join(", ") || "nothing";
    }

    // Looks at the page until `look` answers something, which it returns, and fails with the sentence and what the page shows once the seconds passed.
    async waitUntil(sentence, look, seconds = AppPage.kWaitSeconds) {
        const deadline = Date.now() + seconds * 1000;
        for (;;) {
            const found = await look();
            if (found) {
                return found;
            }

            if (Date.now() > deadline) {
                throw new Error(`${sentence} The page shows ${await this.describe()}.`);
            }

            await DevtoolsSession.pause(AppPage.kPollMilliseconds);
        }
    }

    // Waits until the page shows an element with the name, and returns it.
    waitFor(name, seconds = AppPage.kWaitSeconds) {
        return this.waitUntil(`The page shows no "${name}" after ${seconds} seconds.`, () => this.element(name), seconds);
    }

    // Waits until the page shows an element whose name starts with the text, such as the line of a check that ends with a value the test does not know, and returns its name.
    async waitForStart(prefix, seconds = AppPage.kWaitSeconds) {
        const wanted = AppPage.normalize(prefix);
        const element = await this.waitUntil(`The page shows nothing that starts with "${prefix}" after ${seconds} seconds.`, async () => (await this.elements()).find((each) => each.name.startsWith(wanted)), seconds);
        return element.name;
    }

    // Waits until the text field with the label holds the text.
    waitForText(label, text) {
        return this.waitUntil(`The field "${label}" does not read "${text}".`, async () => (await this.elements()).some((each) => each.role === "textbox" && each.name === label && each.value === text));
    }

    // Waits until the page shows no element with the name.
    waitForNo(name, seconds = AppPage.kWaitSeconds) {
        return this.waitUntil(`The page still shows "${name}" after ${seconds} seconds.`, async () => (await this.element(name)) === null, seconds);
    }

    // Waits until the splash of the page gives way to the app, which a person sees before they press anything, or until the look answers that it did. An app that did not start fails the wait at once with the reason that its splash shows.
    waitForApp(look = AppPage.kShowsApp) {
        return this.waitUntil("The splash still covers the app, which drew no complete frame.", async () => {
            const failure = await this.session.evaluate(AppPage.kFailure);
            if (failure !== "") {
                throw new Error(`The app did not start. ${failure}`);
            }

            return this.session.evaluate(look);
        });
    }

    // The middle of the element with the name, in the pixels of the page, once the page shows the app.
    async point(name) {
        await this.waitForApp();
        const element = await this.waitFor(name);
        const { object } = await this.session.send("DOM.resolveNode", { backendNodeId: element.id });
        const answer = object === undefined ? {} : await this.session.send("Runtime.callFunctionOn", { objectId: object.objectId, functionDeclaration: AppPage.kPlace, returnByValue: true });
        if (answer.result?.value === undefined) {
            throw new Error(`The element "${name}" left the page while the test looked for its place.`);
        }

        return answer.result.value;
    }

    async mouse(type, point, details = {}) {
        await this.session.send("Input.dispatchMouseEvent", { type, x: point.x, y: point.y, ...details });
        await DevtoolsSession.pause(AppPage.kStepMilliseconds);
    }

    // Clicks the middle of the element with the name, as the mouse of a person does.
    async click(name) {
        const point = await this.point(name);
        await this.mouse("mouseMoved", point);
        await this.mouse("mousePressed", point, { button: "left", clickCount: 1 });
        await this.mouse("mouseReleased", point, { button: "left", clickCount: 1 });
    }

    // Turns the mouse wheel over the middle of the element with the name by notches, where positive notches scroll the content up, as the wheel of a person does.
    async wheel(name, notches) {
        const point = await this.point(name);
        await this.mouse("mouseMoved", point);
        await this.mouse("mouseWheel", point, { deltaX: 0, deltaY: -notches * AppPage.kWheelNotch });
    }

    // Presses a key once by the name that pages know it by, such as "Enter", "ArrowDown" or "a", while the named keys of `kModifiers` are held.
    async press(key, held = []) {
        const known = AppPage.kKeys[key] ?? AppPage.characterKey(key);
        const modifiers = held.reduce((bits, name) => bits | AppPage.kModifiers[name], 0);
        const event = { key, code: known.code ?? key, windowsVirtualKeyCode: known.keyCode, modifiers };
        await this.session.send("Input.dispatchKeyEvent", { type: "keyDown", ...event, text: known.text });
        await DevtoolsSession.pause(AppPage.kStepMilliseconds);
        await this.session.send("Input.dispatchKeyEvent", { type: "keyUp", ...event });
        await DevtoolsSession.pause(AppPage.kStepMilliseconds);
    }

    // The key of a letter or a digit, which types itself without Shift.
    static characterKey(key) {
        if (!/^[a-z0-9]$/.test(key)) {
            throw new Error(`The tests of the web know no key "${key}". Press a lowercase letter, a digit or one of ${Object.keys(AppPage.kKeys).map((name) => `"${name}"`).join(", ")}.`);
        }

        const upper = key.toUpperCase();
        return { code: /[0-9]/.test(key) ? `Digit${key}` : `Key${upper}`, keyCode: upper.charCodeAt(0), text: key };
    }

    // Types the lowercase letters and digits of the text with their keys, one press each.
    async type(text) {
        for (const character of text) {
            await this.press(character);
        }
    }

    // Opens a text file with the app, as a browser does with a file of a type that the installed web app declares. A headless browser installs no app, so the test hands the file to the page itself, in the form of the Launch Handler API.
    async openFile(name, text) {
        const file = `new File([${JSON.stringify(text)}], ${JSON.stringify(name)})`;
        const opened = await this.session.evaluate(`window.haylenFileConsumer === undefined ? false : (window.haylenFileConsumer({ files: [{ getFile: async () => ${file} }] }), true)`);
        if (!opened) {
            throw new Error("The page takes no files from the Launch Handler API of the browser.");
        }
    }

    // Saves a picture of the page as a PNG named after the text in the folder of the screenshots of the run, once the page shows a complete frame of the app and nothing of its splash.
    async saveScreenshot(name) {
        await this.waitForApp(AppPage.kShowsAppAlone);
        const { data } = await this.session.send("Page.captureScreenshot", { format: "png" });
        mkdirSync(this.output, { recursive: true });
        writeFileSync(join(this.output, `${name}.png`), Buffer.from(data, "base64"));
    }
}
