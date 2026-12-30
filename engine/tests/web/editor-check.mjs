// Opens the page of the editor check in a headless browser over its debugging protocol and drives the editor contract of the generic web player: it sets a log point and looks at the stack that an error left, reads the error of a failed start once, loads the web module of a plugin by its bytes before two runs, starts the editor module of a plugin, whose inspector, property editor, gizmo, panel and command the editor lists until the module stops, builds a project file by file, runs it, reloads a module, rejects a syntax error, restores the code that runs, applies a failing batch atomically, stops code and a finalizer that never end through the execution budget while the page answers, pauses and resumes the app, inspects the app, runs it again in place while its audio output opens, stops it early and disposes of the runtime, hands the mirror of screen readers a reorder around the element with the focus of the page, which keeps the focus without a focus event, and a menu, whose items stay its items, and then loads a page that names a development server without asking for development, whose app runs outside development, and a page that draws through WebGL2, whose context the browser gets back with the dispose. It prints what happened as JSON, with every error that the page logged, since the audio output must open and close again without one.
// In the Worker mode, with the mode "worker" and a page address that asks for it, the runtime runs in a dedicated worker: `hello` reports it, an audio context that the browser refuses leaves the app without an output, a key and a click of the browser reach the app through the page, a controller that the page reports once the app runs reaches the app, an app that starts while the controller holds a button sees that button up, the mirror of screen readers shows a button of the app and activates it, the web module of a plugin answers a call, opens a screen and pushes a video and an audio stream, a video of the package plays, on a second load of the page the editor terminates a worker that code of the app holds while the page and its heartbeat tell it stopped answering, and on a third load it terminates the runtime before its worker started, which then never starts.
// Run it with Node: `node editor-check.mjs <debugging port> <page address> [worker]`.
import { readFileSync } from "node:fs";
import { DevtoolsSession } from "./support/devtools-session.mjs";
import { EchoServer } from "./support/echo-server.mjs";

class EditorCheck {
    // Every step runs in the page with the project and the editor of the page in reach, once the script of the page ran, which a tab that just opened waits for.
    static kScope = "for (let tries = 0; tries < 300 && typeof EditorCheckPage === 'undefined'; ++tries) { await new Promise((resolve) => setTimeout(resolve, 100)); } const { check, editor } = EditorCheckPage;";
    static kLoadMilliseconds = 30000;

    // The request "plugins" runs the greeter of the bytes of its module with one greeting, then again with another after it stopped the first and took its handler and its native view with it, refuses a plugin without its module and an engine part, which this runtime cannot load, and an empty list stops the greeter and takes its id from the plugins of the page.
    static kPlugins = `
        const greeter = (greeting) => ({ id: 'greeter', module: new TextEncoder().encode(check.greeterModule), parameters: { greeting } });
        const greet = async () => {
            await editor.request('run');
            let answer = 'none';
            for (let tries = 0; tries < 50 && answer === 'none'; ++tries) {
                await new Promise((resolve) => setTimeout(resolve, 100));
                answer = (await editor.request('console', { line: 'lua greeting' })).output.trim();
            }
            return answer;
        };
        await editor.request('clearFiles');
        await editor.request('edit', { operations: [{ op: 'write', path: 'haylen.json', content: check.greeterApp }, { op: 'write', path: 'plugins/greeter/plugin.json', content: check.greeterPlugin }, { op: 'write', path: 'plugins/greeter/source/init.lua', content: check.greeterSource }, { op: 'write', path: 'source/main.lua', content: check.greeterMain }] });
        const loaded = await editor.request('plugins', { plugins: [greeter('Hello')] });
        const first = await greet();
        await editor.request('plugins', { plugins: [greeter('Hi')] });
        const second = await greet();
        const refused = await editor.request('plugins', { plugins: [{ id: 'greeter' }] }).then(() => 'loaded', (error) => error.code);
        const unloadable = await editor.request('plugins', { plugins: [{ id: 'greeter', engineModule: new Uint8Array(8) }] }).then(() => 'loaded', (error) => error.code);
        await editor.request('plugins', { plugins: [] });
        await editor.request('stop');
        return loaded.plugins.join() === 'greeter' && first === 'Hello, Ada' && second === 'Hi, Ada' && refused === 'invalidRequest' && unloadable === 'unsupported' && globalThis.greeterStops === 2 && !Module.haylen.nativePlugins().includes('greeter');
    `;
    // The request "plugins" starts the editor module of the bytes of the inspector kit, which adds an inspector, a property editor, a gizmo, a panel and a command that sends a request of the editor, and the editor lists each one with the id of the plugin and tells every change, while a module that sends the request "dispose" is refused and an item whose editor module is no module refuses the list. An empty list stops the module, and the editor lists nothing of it.
    static kEditorModules = `
        let changes = 0;
        const { extensions } = Module.haylen.editor;
        const listening = extensions.on('changed', () => { changes += 1; });
        const kinds = ['inspector', 'propertyEditor', 'gizmo', 'panel', 'command'];
        await editor.request('plugins', { plugins: [{ id: 'inspector-kit', editorModule: new TextEncoder().encode(check.inspectorModule), parameters: { title: 'Bake the lights' } }] });
        const listed = kinds.map((kind) => extensions.list(kind));
        const answer = await listed[4][0].run();
        const refused = await editor.request('plugins', { plugins: [{ id: 'inspector-kit', editorModule: 7 }] }).then(() => 'loaded', (error) => error.code);
        await editor.request('plugins', { plugins: [] });
        await new Promise((resolve) => setTimeout(resolve, 0));
        listening.disconnect();
        const left = kinds.reduce((count, kind) => count + extensions.list(kind).length, 0);
        const owned = listed.every((entries) => entries.length === 1 && entries[0].plugin === 'inspector-kit');
        const described = listed[0][0].type === 'Camera2D' && listed[1][0].property === 'zoom' && listed[3][0].name === 'inspector-kit.palette' && listed[4][0].title === 'Bake the lights';
        return owned && described && answer === 6 && refused === 'invalidRequest' && globalThis.inspectorKitRefusal === 'invalidRequest' && changes === 10 && left === 0 && globalThis.inspectorKitStops === 1 && !Module.haylen.nativePlugins().includes('inspector-kit');
    `;
    // The editor sets a log point before the first run of the page, whose condition and count hold at the line that fails, and then, while the app is paused, reads the stack that the error left, its locals and an evaluation in its frame, opens a table of the globals and stops an evaluation that never ends.
    static kDebugger = `
        const hits = [];
        Module.haylen.onLogPoint = (hit) => hits.push(hit);
        const { logPoints } = await editor.request('setLogPoints', { path: 'source/main.lua', logPoints: [{ line: 4, message: 'Doubled {doubled}', condition: 'turn > 1', hitCount: 1 }] });
        await editor.request('watchErrors', { watch: true });
        check.errors = [];
        await editor.request('edit', { operations: [{ op: 'write', path: 'haylen.json', content: check.app }, { op: 'write', path: 'source/main.lua', content: check.failing }] });
        await editor.request('run');
        for (let tries = 0; tries < 50 && check.errors.length === 0; ++tries) { await new Promise((resolve) => setTimeout(resolve, 100)); }
        await editor.request('pause');
        const stack = await editor.request('errorStack');
        const failed = stack.frames.find((entry) => entry.function === 'fail');
        const { scopes } = await editor.request('scopes', { frame: failed.frame });
        const { variables } = await editor.request('variables', { reference: scopes.find((scope) => scope.name === 'locals').reference });
        const sum = await editor.request('evaluate', { expression: 'doubled + turn', frame: failed.frame });
        const turns = await editor.request('evaluate', { expression: 'turns' });
        const opened = await editor.request('variables', { reference: turns.reference });
        const endless = await editor.request('evaluate', { expression: '(function() while true do end end)()' }).then(() => 'ended', (error) => error.code);
        await editor.request('resume');
        await editor.request('setLogPoints', { path: 'source/main.lua', logPoints: [] });
        Module.haylen.onLogPoint = undefined;
        const logged = logPoints[0].set && hits.length === 1 && hits[0].path === 'source/main.lua' && hits[0].line === 4 && hits[0].message === 'Doubled 42';
        const shown = stack.message.includes('broken 42') && failed.path === 'source/main.lua' && failed.line === 4 && variables.some((entry) => entry.name === 'doubled' && entry.value === '42');
        return logged && shown && sum.value === '63' && opened.variables[0].name === 'count' && opened.variables[0].value === '3' && endless === 'failed';
    `;
    // A start that fails answers the run with its error, which the page does not hear a second time, and leaves its stack to the debugger.
    static kFailedStart = `
        check.errors = [];
        await editor.request('edit', { operations: [{ op: 'write', path: 'source/main.lua', content: "error('never starts')" }] });
        const ran = await editor.request('run');
        const stack = await editor.request('errorStack');
        await editor.request('watchErrors', { watch: false });
        await new Promise((resolve) => setTimeout(resolve, 200));
        return ran.error.phase === 'startup' && ran.error.message.includes('never starts') && stack.message.includes('never starts') && check.errors.length === 0;
    `;
    // The steps of the mirror of screen readers hand the mirror of the page updates of their own once the runtime is disposed of, so no update of the engine comes between, and every element they give takes the focus and activates, which no step asks the engine for. Each update is the records that the engine writes, in little-endian order: whether it replaces the tree, the focus, the removed ids and each element with its id, parent, order, bounds, offset, role, states, actions, live setting, whether it clips its children, the native view that it shows, the word for its role, its label, its value and its hint, its places in its text and its selection.
    static kMirror = [
        "const mirror = Module.haylenPage.accessibility;",
        "const element = (id, parent, order, role, label) => ({ id, parent, order, bounds: [0, order * 20, 100, 20], role, label });",
        "const records = (replaces, focused, elements) => {",
        "    const bytes = [];",
        "    const add = (size, value) => { const view = new DataView(new ArrayBuffer(8)); view.setBigUint64(0, BigInt(value), true); bytes.push(...new Uint8Array(view.buffer, 0, size)); };",
        "    const decimal = (value) => { const view = new DataView(new ArrayBuffer(4)); view.setFloat32(0, value, true); bytes.push(...new Uint8Array(view.buffer)); };",
        "    const text = (value) => { const encoded = new TextEncoder().encode(value); add(4, encoded.length); bytes.push(...encoded); };",
        "    add(1, replaces ? 1 : 0); add(8, focused); add(4, 0); add(4, elements.length);",
        "    for (const each of elements) {",
        "        add(8, each.id); add(8, each.parent); add(4, each.order);",
        "        [...each.bounds, 0, 0].forEach(decimal);",
        "        [mirror.constructor.kRoleNames.indexOf(each.role), 0, 0].forEach((small) => add(1, small)); add(2, 0); add(2, 3);",
        "        add(8, 0); text(''); text(each.label); text(''); text('');",
        "        for (let field = 0; field < 7; ++field) { add(4, 0); }",
        "    }",
        "    return new Uint8Array(bytes);",
        "};",
        "const update = (replaces, focused, elements) => mirror.update(records(replaces, focused, elements));",
    ].join(" ");
    // A list of five buttons whose third one has the focus of the page moves that button to the front, with `moveBefore` or without it, and the button stays the same element of the page that keeps the focus without a focus event.
    static kReorder = "const list = element(1, 0, 0, 'list', 'Items'); const items = (ids) => ids.map((id, order) => element(id, 1, order, 'button', 'Item ' + id)); update(true, 4, [list, ...items([2, 3, 4, 5, 6])]); const focused = mirror.nodes.get(4n); focused.focus({ preventScroll: true }); const held = document.activeElement === focused; const events = []; const heard = (event) => events.push(event.type); const layer = document.getElementById('haylen-accessibility'); layer.addEventListener('focusin', heard); layer.addEventListener('focusout', heard); const moveBefore = Object.getOwnPropertyDescriptor(Element.prototype, 'moveBefore'); if (hideMoveBefore) { delete Element.prototype.moveBefore; } try { update(false, 4, items([4, 2, 3, 5, 6])); } finally { if (hideMoveBefore && moveBefore) { Object.defineProperty(Element.prototype, 'moveBefore', moveBefore); } layer.removeEventListener('focusin', heard); layer.removeEventListener('focusout', heard); } const labels = Array.from(focused.parentElement.children, (child) => child.getAttribute('aria-label')).join(', '); return held && document.activeElement === focused && mirror.nodes.get(4n) === focused && events.length === 0 && labels === 'Item 4, Item 2, Item 3, Item 5, Item 6';";

    constructor(session, url, worker) {
        this.session = session;
        this.url = url;
        this.worker = worker;
        this.loaded = null;
        // Why each step that did not hold failed, which join the log, since the report names only the first failure.
        this.failures = [];
        session.listen("Page.loadEventFired", () => this.loaded?.());
        // The log of the engine reaches the console as lines that start with their time, and every other error of the page is a failure, such as one of the audio output.
        session.failsOn = (entry) => (entry.type === "error" && !entry.text.startsWith("[") ? "The page logged an error: " + entry.text : null);
    }

    static readyScript(worker) {
        return `for (let tries = 0; tries < 300 && !(window.Module && Module.haylen && Module.haylen.editor); ++tries) { await new Promise((resolve) => setTimeout(resolve, 100)); } const hello = await Module.haylen.editor.request('hello'); return hello.protocol === 6 && hello.capabilities.packageEditing && hello.capabilities.editorModules && !hello.capabilities.engineModules && hello.capabilities.debugging && hello.capabilities.developmentReload && hello.capabilities.workerHosting === ${worker} && hello.storage.available && hello.storage.namespace === 'editor-check';`;
    }

    static font(name) {
        return readFileSync(new URL("../data/fonts/" + name, import.meta.url)).toString("base64");
    }

    // Loads the page and waits for its load event within a bound, so no step runs in the page that the navigation replaces.
    async navigate(address = this.url) {
        const load = new Promise((resolve) => (this.loaded = resolve));
        await this.session.navigate(address);
        await Promise.race([load, DevtoolsSession.pause(EditorCheck.kLoadMilliseconds)]);
        this.loaded = null;
    }

    // Runs a script in a page and answers what it returned, or that it took longer than the seconds.
    async evaluate(script, seconds, sessionId) {
        const expression = `(async () => { ${EditorCheck.kScope} ${script} })()`;
        const evaluation = this.session.send("Runtime.evaluate", { expression, awaitPromise: true, returnByValue: true }, sessionId, seconds + DevtoolsSession.kAnswerSeconds);
        return Promise.race([evaluation, DevtoolsSession.pause(seconds * 1000).then(() => ({ timedOut: true }))]);
    }

    // Records whether a script of the page that answers whether the step held answered `true` within the seconds, and keeps why it did not as the failure.
    record(name, answer, seconds, place) {
        const reached = answer.result?.value === true;
        this.session.step(name, reached);
        if (!reached) {
            const thrown = answer.exceptionDetails?.exception?.description;
            const why = answer.timedOut ? `took longer than ${seconds} seconds.` : thrown ? `threw: ${thrown}` : `did not hold: ${JSON.stringify(answer.result?.value ?? null)}`;
            this.failures.push(`${place} ${why}`);
            this.session.fail(`${place} ${why}`);
        }

        return reached;
    }

    async step(name, script, seconds) {
        return this.record(name, await this.evaluate(script, seconds, undefined), seconds, `The step "${name}"`);
    }

    // Opens the page a second time in a tab of its own, whose runtime finds the storage namespace held by the first tab, and closes the tab again.
    async secondTab(name, script, seconds) {
        const session = this.session;
        const { targetId } = await session.send("Target.createTarget", { url: this.url }, null);
        const { sessionId } = await session.send("Target.attachToTarget", { targetId, flatten: true }, null);
        await session.send("Runtime.enable", {}, sessionId);
        const answer = await this.evaluate(script, seconds, sessionId);
        await session.send("Target.closeTarget", { targetId }, null);
        await session.send("Page.bringToFront");
        return this.record(name, answer, seconds, "The second tab of the page");
    }

    // The contexts of the page stay from the first output on, so the browser refuses one before any app of the page plays a sound.
    async refuseAudio() {
        await this.step("refused an audio output", "const original = window.AudioContext; window.AudioContext = function () { throw new Error('The check refuses the audio context.'); }; await editor.request('clearFiles'); await editor.request('edit', { operations: [{ op: 'write', path: 'haylen.json', content: check.app }, { op: 'write', path: 'source/main.lua', content: EditorCheckPage.kTone }] }); await editor.request('run'); let state = ''; for (let tries = 0; tries < 30 && state !== 'unavailable'; ++tries) { await new Promise((resolve) => setTimeout(resolve, 100)); state = (await editor.request('console', { line: \"lua require('haylen.audio').outputState()\" })).output.trim(); } window.AudioContext = original; await editor.request('stop'); return state === 'unavailable' || state;", 20);
    }

    // In the Worker mode a key and a click of the browser reach the app through the page, and the page reaches the worker for audio, gamepads, the mirror of screen readers, plugins and videos.
    async followWorker() {
        // Every request settles: a package without files has no app to run, and an app that stops while it is paused takes no changes, which the next app reads as it starts instead of taking them as changes.
        await this.step("answered what no app takes", "const codeOf = (request) => request.then(() => null, (error) => error.code); await editor.request('clearFiles'); const empty = await codeOf(editor.request('run')); await editor.request('edit', { operations: [{ op: 'write', path: 'haylen.json', content: check.app }, { op: 'write', path: 'source/main.lua', content: check.input }] }); await editor.request('run'); await editor.request('pause'); await editor.request('edit', { operations: [{ op: 'write', path: 'source/main.lua', content: check.input + '\\n' }] }); const overtaken = codeOf(editor.request('applyChanges')); await editor.request('stop'); const reports = []; Module.haylen.onReloaded = (report) => reports.push(report); await editor.request('run'); await new Promise((resolve) => setTimeout(resolve, 300)); Module.haylen.onReloaded = undefined; await editor.request('stop'); return (empty === 'notRunning' && (await overtaken) === 'notRunning' && reports.length === 0) || JSON.stringify({ empty, overtaken: await overtaken, reports });", 30);
        await this.step("prepared input", "await editor.request('clearFiles'); await editor.request('edit', { operations: [{ op: 'write', path: 'haylen.json', content: check.app }, { op: 'write', path: 'source/main.lua', content: check.input }] }); const ran = await editor.request('run'); await new Promise((resolve) => setTimeout(resolve, 300)); return ran.error === null;", 30);
        await this.session.send("Input.dispatchMouseEvent", { type: "mousePressed", x: 320, y: 180, button: "left", clickCount: 1 });
        await this.session.send("Input.dispatchMouseEvent", { type: "mouseReleased", x: 320, y: 180, button: "left", clickCount: 1 });
        await this.session.send("Input.dispatchKeyEvent", { type: "keyDown", code: "Space", key: " ", windowsVirtualKeyCode: 32 });
        await this.session.send("Input.dispatchKeyEvent", { type: "keyUp", code: "Space", key: " ", windowsVirtualKeyCode: 32 });
        await this.step("took input", "let took = false; for (let tries = 0; tries < 50 && !took; ++tries) { await new Promise((resolve) => setTimeout(resolve, 100)); const answer = await editor.request('console', { line: 'lua keys .. \\',\\' .. clicks .. \\',\\' .. math.floor(x) .. \\',\\' .. math.floor(y)' }); const [keys, clicks, x, y] = answer.output.trim().split(',').map(Number); took = keys === 1 && clicks === 1 && Math.abs(x - 320 * devicePixelRatio) <= 2 && Math.abs(y - 180 * devicePixelRatio) <= 2; } return took;", 20);
        // The engine hides the buttons that are down when an app starts, so the controller connects only once the app read the first frame without it, and a run of the app while the south button stays down starts with that button hidden.
        await this.step("read a gamepad", "await editor.request('edit', { operations: [{ op: 'write', path: 'source/main.lua', content: check.gamepad }] }); await editor.request('run'); const read = async () => (await editor.request('console', { line: 'lua table.concat(pad, \\',\\')' })).output.trim(); let idle = false; for (let tries = 0; tries < 50 && !idle; ++tries) { await new Promise((resolve) => setTimeout(resolve, 100)); idle = (await read()) === 'false,,false,0.00'; } Object.defineProperty(navigator, 'getGamepads', { configurable: true, value: () => [check.pad] }); let pressed = false; for (let tries = 0; tries < 50 && idle && !pressed; ++tries) { await new Promise((resolve) => setTimeout(resolve, 100)); pressed = (await read()) === 'true,' + check.pad.id + ',true,1.00'; } return pressed;", 20);
        await this.step("hid a button held at the start", "await editor.request('run'); const read = async () => (await editor.request('console', { line: 'lua table.concat(pad, \\',\\')' })).output.trim(); let answer = ''; for (let tries = 0; tries < 50 && !answer.startsWith('true,'); ++tries) { await new Promise((resolve) => setTimeout(resolve, 100)); answer = await read(); } return answer === 'true,' + check.pad.id + ',false,1.00';", 20);
        await this.step("mirrored the interface", "await editor.request('edit', { operations: [{ op: 'write', path: 'source/main.lua', content: check.interface }] }); await editor.request('run'); let node = null; for (let tries = 0; tries < 50 && node === null; ++tries) { await new Promise((resolve) => setTimeout(resolve, 100)); node = document.querySelector('#haylen-accessibility [role=button][aria-label=Play]'); } node.click(); let clicked = false; for (let tries = 0; tries < 50 && !clicked; ++tries) { await new Promise((resolve) => setTimeout(resolve, 100)); const answer = await editor.request('console', { line: 'lua tostring(clicked)' }); clicked = answer.output.includes('true'); } return clicked;", 20);
        await this.step("answered through a plugin", "const context = Module.haylen.createPluginContext('probe', {}); context.addHandler('echo', (params) => ({ echoed: params.text })); context.addScreen('pick', (params, handle) => handle.resolve({ picked: params.choice })); const frames = context.openVideoStream('frames'); const tone = context.openAudioStream('tone', { sampleRate: 48000, channels: 1 }); const canvas = new OffscreenCanvas(8, 4); canvas.getContext('2d').fillRect(0, 0, 8, 4); let pushed = 0; let sounded = 0; const pusher = setInterval(() => { pushed += frames.push(canvas) ? 1 : 0; sounded += tone.push(new Float32Array(480)); }, 50); await editor.request('edit', { operations: [{ op: 'write', path: 'haylen.json', content: check.probeApp }, { op: 'write', path: 'plugins/probe/plugin.json', content: check.probePlugin }, { op: 'write', path: 'plugins/probe/source/init.lua', content: check.probeSource }, { op: 'write', path: 'source/main.lua', content: check.probeMain }] }); await editor.request('run'); let output = ''; for (let tries = 0; tries < 50 && !output.startsWith('hello,blue,true'); ++tries) { await new Promise((resolve) => setTimeout(resolve, 100)); output = (await editor.request('console', { line: \"lua (results.echo or 'none') .. ',' .. (results.screen or 'none') .. ',' .. tostring(stream.frameCount > 0) .. ',' .. stream.width\" })).output.trim(); } clearInterval(pusher); return output === 'hello,blue,true,8' && pushed > 0 && sounded > 0;", 20);
        await this.session.send("Runtime.evaluate", { expression: `EditorCheckPage.check.clip = "${readFileSync(new URL("../data/video/clip.mp4", import.meta.url)).toString("base64")}"`, returnByValue: true });
        await this.step("played a video", "const clip = Uint8Array.from(atob(check.clip), (character) => character.charCodeAt(0)); await editor.request('edit', { operations: [{ op: 'write', path: 'haylen.json', content: check.app }, { op: 'remove', path: 'plugins/probe/plugin.json' }, { op: 'remove', path: 'plugins/probe/source/init.lua' }, { op: 'write', path: 'content/clip.mp4', content: clip }, { op: 'write', path: 'source/main.lua', content: check.videoMain }] }); await editor.request('run'); let output = ''; for (let tries = 0; tries < 250 && !output.startsWith('ready,true') && !output.startsWith('failed'); ++tries) { await new Promise((resolve) => setTimeout(resolve, 100)); output = (await editor.request('console', { line: \"lua clip.state .. ',' .. tostring(clip.width > 0 and clip.frameCount > 0) .. ',' .. tostring(clip.failure and clip.failure.message)\" })).output.trim(); } return output.startsWith('ready,true') || output;", 30);
    }

    async followEditor() {
        await this.session.send("Runtime.evaluate", { expression: `EditorCheckPage.check.fonts = ["${EditorCheck.font("lilita-one-regular.ttf")}", "${EditorCheck.font("crimson-text-regular.ttf")}"]`, returnByValue: true });
        const refusedScript = `${EditorCheck.readyScript(this.worker).replace(/return hello\.protocol.*$/, "")} await editor.request('clearFiles'); await editor.request('edit', { operations: [{ op: 'write', path: 'haylen.json', content: check.app }, { op: 'write', path: 'source/main.lua', content: check.note }] }); await editor.request('run'); const answer = await editor.request('console', { line: 'lua tostring(written) .. " " .. failure.code .. " " .. failure.message' }); return hello.storage.available === false && hello.storage.namespace === 'editor-check' && hello.storage.reason.includes('Another tab') && answer.output.includes('false unavailable Another tab') || JSON.stringify({ storage: hello.storage, output: answer.output });`;
        await this.secondTab("kept the storage namespace to one tab", refusedScript, 60);

        await this.step("hid and showed the canvas", "await editor.request('clearFiles'); await editor.request('edit', { operations: [{ op: 'write', path: 'haylen.json', content: check.app }, { op: 'write', path: 'source/main.lua', content: check.canvas }] }); await editor.request('run'); const lua = async (line) => (await editor.request('console', { line: 'lua ' + line })).output.trim(); const size = \"string.format('%dx%d', window.framebufferSize())\"; await new Promise((resolve) => setTimeout(resolve, 300)); const heardBefore = await lua('#sizes'); const density = await lua('window.pixelDensity()'); Module.canvas.style.display = 'none'; await new Promise((resolve) => setTimeout(resolve, 500)); const hidden = await lua(size); const hiddenDensity = await lua('window.pixelDensity()'); const counted = Number(await lua('count')); await new Promise((resolve) => setTimeout(resolve, 500)); const ranOn = Number(await lua('count')) > counted; const heardHidden = await lua('#sizes'); Module.canvas.style.display = ''; const expected = Math.round(640 * devicePixelRatio) + 'x' + Math.round(360 * devicePixelRatio); let shown = ''; for (let tries = 0; tries < 50 && shown !== expected; ++tries) { await new Promise((resolve) => setTimeout(resolve, 100)); shown = await lua(size); } const heard = await lua(\"sizes[#sizes] or ''\"); const written = await lua(\"(pcall(require('haylen.storage').writeText, 'note.txt', 'kept'))\"); return (hidden === '0x0' && hiddenDensity === density && heardHidden === heardBefore && ranOn && shown === expected && heard === expected && written === 'true' && check.errors.length === 0) || JSON.stringify({ hidden, density, hiddenDensity, heardBefore, heardHidden, ranOn, shown, heard, written, errors: check.errors });", 30);
        // The button of the project draws, so its counters stand above 0.
        await this.step("reported the counters of the rendering", "check.stats = null; const drawn = () => check.stats !== null && check.stats.rendering.drawCalls > 0 && check.stats.rendering.passes > 0; for (let tries = 0; tries < 50 && !drawn(); ++tries) { await new Promise((resolve) => setTimeout(resolve, 100)); } return (drawn() && check.stats.drawCalls === undefined) || JSON.stringify(check.stats);", 30);
        const server = await EchoServer.start();
        await this.step("sent and read binary messages", `await editor.request('clearFiles'); await editor.request('edit', { operations: [{ op: 'write', path: 'haylen.json', content: check.app }, { op: 'write', path: 'source/main.lua', content: "local address = '${server.address}'\\n" + check.messages }] }); await editor.request('run'); let output = 'waiting'; for (let tries = 0; tries < 100 && output === 'waiting'; ++tries) { await new Promise((resolve) => setTimeout(resolve, 100)); output = (await editor.request('console', { line: 'lua result' })).output.trim(); } return output === 'true true 9 300 0.5 812 200 50.0 true -4 false' || output;`, 30);
        await this.step("loaded plugins before a run", EditorCheck.kPlugins, 60);
        await this.step("listed the extensions of an editor module", EditorCheck.kEditorModules, 30);
        await this.step("ran","await editor.request('clearFiles'); const edited = await editor.request('edit', { operations: [{ op: 'write', path: 'haylen.json', content: check.app }, { op: 'write', path: 'source/main.lua', content: check.main }, { op: 'write', path: 'source/settings.lua', content: check.first }] }); const ran = await editor.request('run'); return ran.revision === edited.revision && ran.app.name === 'Editor Check' && ran.error === null;", 30);
        if (!this.worker) {
            await this.step("stopped a failed page call", "const lines = []; Module.haylen.onLog = (level, message) => { if (level === 'error') lines.push(message); }; Module.ccall('haylen_web_languages', null, ['string'], ['not JSON']); for (let tries = 0; tries < 50 && lines.length === 0; ++tries) { await new Promise((resolve) => setTimeout(resolve, 100)); } Module.haylen.onLog = undefined; const answer = await editor.request('console', { line: 'lua 1 + 1' }); return (lines.some((line) => line.includes('\"haylen_web_languages\". The list of languages that the page reported is not valid JSON.')) && answer.output.includes('2')) || JSON.stringify({ lines, output: answer.output });", 20);
        }

        await this.step("reloaded", "await editor.request('edit', { operations: [{ op: 'write', path: 'source/settings.lua', content: check.second }] }); const applied = await editor.request('applyChanges'); return applied.report.modules[0] === 'source/settings.lua' && applied.report.rejected.length === 0;", 20);
        await this.step("rejected a syntax error", "await editor.request('edit', { operations: [{ op: 'write', path: 'source/settings.lua', content: 'return {step = ' }] }); const applied = await editor.request('applyChanges'); const rejected = applied.report.rejected[0]; return rejected.path === 'source/settings.lua' && rejected.error.code === 'syntax' && rejected.error.phase === 'reload' && rejected.error.file === 'source/settings.lua' && rejected.error.line === 1;", 20);
        await this.step("restored", "await editor.request('edit', { operations: [{ op: 'write', path: 'source/settings.lua', content: check.second }] }); const applied = await editor.request('applyChanges'); const answer = await editor.request('console', { line: 'lua settings.step' }); return applied.report.restored[0] === 'source/settings.lua' && applied.report.resumed && answer.output.includes('2');", 20);
        await this.step("reported each file", "const [first, second] = check.fonts.map((encoded) => Uint8Array.from(atob(encoded), (character) => character.charCodeAt(0))); await editor.request('edit', { operations: [{ op: 'write', path: 'content/fonts/title.ttf', content: first }, { op: 'write', path: 'source/spare.lua', content: 'return {spare = true}' }] }); await editor.request('applyChanges'); await editor.request('console', { line: \"lua title = require('haylen.assets').font('fonts/title.ttf') require('haylen.text').addFontFamily('title', title) spare = require('spare').spare\" }); await editor.request('edit', { operations: [{ op: 'write', path: 'source/settings.lua', content: check.first }, { op: 'remove', path: 'source/spare.lua' }, { op: 'write', path: 'source/notes.txt', content: 'Notes.' }, { op: 'write', path: 'content/fonts/title.ttf', content: second }, { op: 'write', path: 'content/data.json', content: '{}' }] }); const { report } = await editor.request('applyChanges'); const changes = Object.fromEntries(report.files.map((file) => [file.path, file.change])); await editor.request('edit', { operations: [{ op: 'remove', path: 'content/fonts/title.ttf' }, { op: 'remove', path: 'content/data.json' }, { op: 'remove', path: 'source/notes.txt' }] }); return (report.restarted === false && changes['source/settings.lua'] === 'inPlace' && changes['source/spare.lua'] === 'inPlace' && changes['source/notes.txt'] === 'ignored' && changes['content/fonts/title.ttf'] === 'inPlace' && changes['content/data.json'] === 'nextLoad' && report.files.every((file) => file.reason.length > 0)) || JSON.stringify(report);", 20);
        await this.step("applied atomically", "const before = await editor.request('edit', { operations: [] }); let refused = null; try { await editor.request('edit', { operations: [{ op: 'write', path: 'source/extra.lua', content: 'return 1' }, { op: 'write', path: 'content/extra.txt', content: 'Extra' }, { op: 'remove', path: 'source/missing.lua' }] }); } catch (error) { refused = error.code; } const left = []; for (const path of ['source/extra.lua', 'content/extra.txt']) { await editor.request('edit', { operations: [{ op: 'remove', path }] }).then(() => left.push(path), (error) => { if (error.code !== 'missingFile') left.push(error.code); }); } let invalid = null; try { await editor.request('edit', { operations: [{ op: 'write', path: '../outside.lua', content: '' }] }); } catch (error) { invalid = error.code; } const renamed = await editor.request('edit', { operations: [{ op: 'rename', from: 'source/settings.lua', to: 'source/settings.lua' }, { op: 'rename', from: 'source/settings.lua', to: 'source/moved.lua' }, { op: 'rename', from: 'source/moved.lua', to: 'source/settings.lua' }] }); return refused === 'missingFile' && left.length === 0 && invalid === 'invalidPath' && renamed.revision === before.revision + 1;", 20);
        await this.step("kept the project budget", "let large = null; try { await editor.request('edit', { operations: [{ op: 'write', path: 'content/large.bin', content: new Uint8Array(2 * 1048576) }] }); } catch (error) { large = error.code; } let many = null; try { await editor.request('edit', { operations: Array.from({ length: 20 }, (_, index) => ({ op: 'write', path: 'content/item-' + index + '.txt', content: 'item' })) }); } catch (error) { many = error.code; } let broken = null; try { await editor.request('loadZip', { bytes: new Uint8Array([1, 2, 3]) }); } catch (error) { broken = error.code; } return large === 'projectBudget' && many === 'projectBudget' && broken === 'package';", 20);
        await this.step("stopped endless code", "check.errors = []; await editor.request('edit', { operations: [{ op: 'write', path: 'source/main.lua', content: check.endless }] }); const started = performance.now(); await editor.request('run'); for (let tries = 0; tries < 150 && check.errors.length === 0; ++tries) { await new Promise((resolve) => setTimeout(resolve, 100)); } const error = check.errors[0]; return error !== undefined && error.code === 'executionBudget' && error.callback === 'update' && error.file === 'source/main.lua' && performance.now() - started < 10000;", 30);
        await this.step("stopped an endless finalizer", "check.errors = []; await editor.request('edit', { operations: [{ op: 'write', path: 'source/main.lua', content: check.finalizer }] }); await editor.request('run'); for (let tries = 0; tries < 150 && check.errors.length === 0; ++tries) { await new Promise((resolve) => setTimeout(resolve, 100)); } const error = check.errors[0]; return error !== undefined && error.code === 'executionBudget' && error.callback === 'update' && error.file === 'source/main.lua';", 30);
        await this.step("paused and resumed", "await editor.request('edit', { operations: [{ op: 'write', path: 'source/main.lua', content: check.main }] }); await editor.request('run'); const counted = async () => Number((await editor.request('evaluate', { expression: 'count' })).value); const passes = async (from) => { for (let tries = 0; tries < 50; ++tries) { if ((await counted()) > from) return true; await new Promise((resolve) => setTimeout(resolve, 100)); } return false; }; const counts = await passes(0); const paused = await editor.request('pause'); const before = await counted(); const held = editor.request('console', { line: 'lua count' }); const waited = await Promise.race([held.then(() => 'answered'), new Promise((resolve) => setTimeout(() => resolve('waited'), 500))]); const still = await counted(); const resumed = await editor.request('resume'); await held; const went = await passes(still); return (counts && paused.paused === true && resumed.paused === false && waited === 'waited' && still === before && went) || JSON.stringify({ counts, waited, before, still, went });", 20);
        await this.step("inspected","await editor.request('edit', { operations: [{ op: 'write', path: 'source/main.lua', content: check.main }] }); await editor.request('run'); const list = async (path) => (await editor.request('inspect', { path })).entries; const settings = await list('globals.settings'); await editor.request('console', { line: \"lua buoys = require('haylen.nodes').newWorld() require('haylen.nodes3d').tree(buoys):add({name = 'Buoy', position = {1, 2, 3}})\" }); const nodes = 'worlds3d.' + (await list('worlds3d')).at(-1).key + '.nodes'; const buoy = (await list(nodes))[0].key; const position = (await list(nodes + '.' + buoy)).find((entry) => entry.key === 'position'); return settings.some((entry) => entry.key === 'step') && buoy.startsWith('Buoy#') && position.value === '(1, 2, 3)';", 20);
        await this.step("refused native code", "const ask = async (call) => (await editor.request('console', { line: 'lua select(2, pcall(' + call + '))' })).output; const loaded = await ask(\"require('haylen.native').load, 'missing'\"); const called = await ask(\"require('haylen.native').callback, 'void (int32_t value)', function() end\"); return loaded.includes('library \\\"missing\\\" loads only when the app links it') && loaded.includes('A web page links none, so a web app reaches JavaScript through \\\"haylen.bridge\\\" instead.') && called.includes('This platform makes no native callback') && called.includes('A web app reaches JavaScript through \\\"haylen.bridge\\\" instead.');", 10);
        await this.step("stopped early", "const early = editor.request('run').then(() => null, (error) => error.code); await editor.request('stop'); const settled = await early; const ran = await editor.request('run'); await new Promise((resolve) => setTimeout(resolve, 500)); return (settled === null || settled === 'notRunning') && ran.error === null;", 30);
        await this.step("restarted cleanly", "const Original = window.AudioWorkletNode; let connected = 0; window.AudioWorkletNode = class extends Original { constructor(context, name, options) { super(context, name, options); if (name === 'haylen-audio') { connected += 1; const disconnect = this.disconnect.bind(this); this.disconnect = (...values) => { connected -= 1; return disconnect(...values); }; } } }; const lines = []; Module.haylen.onLog = (level, message) => lines.push(message); await editor.request('edit', { operations: [{ op: 'write', path: 'source/main.lua', content: check.stale }] }); await editor.request('run'); for (let tries = 0; tries < 50 && connected !== 1; ++tries) { await new Promise((resolve) => setTimeout(resolve, 100)); } const opened = connected; await editor.request('edit', { operations: [{ op: 'write', path: 'source/main.lua', content: check.next }] }); await editor.request('run'); lines.length = 0; for (let round = 0; round < 2; ++round) { await editor.request('run'); } const last = lines.length; const outlived = () => lines.slice(last).some((line) => line.includes('The next run outlived')); for (let tries = 0; tries < 100 && !outlived(); ++tries) { await new Promise((resolve) => setTimeout(resolve, 100)); } for (let tries = 0; tries < 50 && connected !== 1; ++tries) { await new Promise((resolve) => setTimeout(resolve, 100)); } window.AudioWorkletNode = Original; Module.haylen.onLog = undefined; const stale = lines.filter((line) => line.includes('Stale')); const audio = Module.haylenPage.audio; return (outlived() && opened === 1 && connected === 1 && audio.outputs.size === 1 && audio.contexts.size === 1 && stale.length === 0) || JSON.stringify({ outlived: outlived(), opened, connected, outputs: audio.outputs.size, contexts: audio.contexts.size, stale });", 30);
        await this.step("disposed", "await editor.request('pause'); const held = editor.request('console', { line: 'lua 1' }).then(() => null, (error) => error.code); const slow = new TextEncoder().encode(\"export default class { async start() { window.slowPlugin = 'started'; await new Promise((resolve) => setTimeout(resolve, 500)); } stop() { window.slowPlugin = 'stopped'; } }\"); const loading = editor.request('plugins', { plugins: [{ id: 'slow', module: slow }] }).then(() => null, (error) => error.code); const reach = async (state) => { for (let tries = 0; tries < 50 && window.slowPlugin !== state; ++tries) { await new Promise((resolve) => setTimeout(resolve, 100)); } return window.slowPlugin === state; }; const started = await reach('started'); const answer = await editor.request('dispose'); const waiting = await held; const refused = await loading; const stopped = await reach('stopped'); let after = null; try { await editor.request('hello'); } catch (error) { after = error.code; } return answer.disposed && waiting === 'disposed' && started && refused === 'disposed' && stopped && after === 'disposed';", 30);
        await this.step("left the document to the site", "const wheel = new WheelEvent('wheel', { deltaY: 40, bubbles: true, cancelable: true }); Module.canvas.dispatchEvent(wheel); const left = [...document.querySelectorAll('[id^=\"haylen-\"], textarea')].map((element) => element.id || element.tagName); return !wheel.defaultPrevented && left.length === 0;", 5);
        await this.step("kept the focus through a reorder", `${EditorCheck.kMirror} const hideMoveBefore = false; ${EditorCheck.kReorder}`, 10);
        await this.step("kept the focus through a reorder without moveBefore", `${EditorCheck.kMirror} const hideMoveBefore = true; ${EditorCheck.kReorder}`, 10);
        await this.step("kept the items of a menu in the menu", `${EditorCheck.kMirror} update(true, 0, [element(1, 0, 0, 'menu', 'File'), element(2, 1, 0, 'menuItem', 'Open'), element(3, 1, 1, 'menuItem', 'Save')]); const menu = mirror.nodes.get(1n); const holder = mirror.nodes.get(2n).parentElement; return menu.getAttribute('role') === 'menu' && holder.parentElement === menu && holder.getAttribute('role') === 'none' && mirror.nodes.get(3n).parentElement === holder && mirror.nodes.get(2n).getAttribute('role') === 'menuitem';`, 10);
    }

    // On a second load the editor terminates a worker that code of the app holds, and on a third load the runtime before its worker started.
    async followTermination() {
        await this.navigate();
        await this.step("ready again", EditorCheck.readyScript(this.worker), 40);
        await this.step("terminated a stuck worker", "await editor.request('clearFiles'); await editor.request('edit', { operations: [{ op: 'write', path: 'haylen.json', content: check.stuckApp }, { op: 'write', path: 'source/main.lua', content: check.stuck }] }); editor.request('run').catch(() => undefined); for (let tries = 0; tries < 100 && Module.haylen.editor.heartbeat() < 2000; ++tries) { await new Promise((resolve) => setTimeout(resolve, 100)); } const silent = Module.haylen.editor.heartbeat() >= 2000; const waiting = editor.request('hello').then(() => null, (error) => error.code); const stops = []; Module.haylen.onStopped = (stopped) => stops.push(stopped.status); await Module.haylen.editor.terminate(); let after = null; try { await editor.request('hello'); } catch (error) { after = error.code; } return stops.length === 1 && stops[0] === null && silent && (await waiting) === 'terminated' && after === 'terminated';", 30);
        await this.navigate(this.url + "&hold=1");
        await this.step("terminated before the worker started", "for (let tries = 0; tries < 300 && !(window.Module && Module.haylen && Module.haylen.editor); ++tries) { await new Promise((resolve) => setTimeout(resolve, 100)); } const waiting = editor.request('hello').then(() => null, (error) => error.code); await Module.haylen.editor.terminate(); Module.removeRunDependency('check'); await new Promise((resolve) => setTimeout(resolve, 500)); let after = null; try { await editor.request('hello'); } catch (error) { after = error.code; } let drawable = true; try { Module.canvas.getContext('2d'); } catch (error) { drawable = false; } return (await waiting) === 'terminated' && after === 'terminated' && drawable;", 30);
    }

    // A project without shaders of its own draws in 3D with those that the page downloads from next to the runtime. While the browser refuses the files with their code, the page hears why once, which the step takes out of the errors that later steps read, and the next run asks for them again, and then the same project draws from a zipped package and from files that the editor wrote.
    async followShaders() {
        const files = "const file = async (path) => await (await fetch('shaders/' + path)).text(); const operations = [{ op: 'write', path: 'haylen.json', content: await file('haylen.json') }, { op: 'write', path: 'source/main.lua', content: await file('source/main.lua') }];";
        const batch = `${files} await editor.request('clearFiles'); await editor.request('edit', { operations }); const ran = await editor.request('run');`;
        const draws = "let views = 0; for (let tries = 0; tries < 300 && views < 1; ++tries) { await new Promise((resolve) => setTimeout(resolve, 100)); views = Number((await editor.request('console', { line: 'lua views' })).output.trim()); }";
        if (!this.worker) {
            await this.session.send("Network.enable");
            await this.session.send("Network.setBlockedURLs", { urls: ["*haylen-shaders/*.shaders*"] });
            await this.step("told once why it draws no 3D", `const before = check.errors.length; ${batch} for (let tries = 0; tries < 100 && check.errors.length === before; ++tries) { await new Promise((resolve) => setTimeout(resolve, 100)); } await new Promise((resolve) => setTimeout(resolve, 500)); const heard = check.errors.splice(before).map((error) => error.message); return ran.error === null && heard.length === 1 && heard[0].includes('did not download') ? true : heard;`, 40);
            await this.session.send("Network.setBlockedURLs", { urls: [] });
        }

        await this.step("drew 3D from a zipped package", `const ran = await editor.request('loadZip', { bytes: await (await fetch('shaders.zip')).arrayBuffer() }); ${draws} return ran.error === null && views === 1;`, 60);
        await this.step("drew 3D from the files of the editor", `${batch} ${draws} return ran.error === null && views === 1;`, 60);
    }

    // A page that names a development server without asking for development runs the app outside development, which never connects to the server.
    async followOutside() {
        const outside = new URL(this.url);
        outside.searchParams.set("server", "ws://127.0.0.1:9/haylen/development");
        await this.navigate(outside.href);
        await this.step("stayed outside development", `${EditorCheck.readyScript(this.worker).replace(/return hello\.protocol.*$/, "")} await editor.request('clearFiles'); await editor.request('edit', { operations: [{ op: 'write', path: 'haylen.json', content: check.outsideApp }, { op: 'write', path: 'source/main.lua', content: check.outside }] }); const ran = await editor.request('run'); const globals = await editor.request('inspect', { path: 'globals' }); const outside = globals.entries.find((entry) => entry.key === 'outside'); return !hello.capabilities.developmentReload && !hello.capabilities.cancellation && ran.error === null && outside?.value === 'true' || JSON.stringify({ capabilities: hello.capabilities, error: ran.error, outside });`, 60);
    }

    // The runtime of a page that draws through WebGL2 hands the context of its canvas back to the browser as the editor disposes of it, while the canvas of the Worker mode belongs to the worker, which ends with its context.
    async followContext() {
        const drawn = new URL(this.url);
        drawn.searchParams.set("graphicsApi", "webGl2");
        await this.navigate(drawn.href);
        await this.step("handed the WebGL2 context back", `${EditorCheck.readyScript(this.worker).replace(/return hello\.protocol.*$/, "")} await editor.request('clearFiles'); await editor.request('edit', { operations: [{ op: 'write', path: 'haylen.json', content: check.app }, { op: 'write', path: 'source/main.lua', content: "require('haylen.scene').push({})" }] }); const ran = await editor.request('run'); const context = Module.canvas.getContext('webgl2'); const drew = context !== null && !context.isContextLost(); await editor.request('dispose'); return ran.error === null && drew && context.isContextLost();`, 60);
    }

    static async run([port, url, mode]) {
        const session = await DevtoolsSession.attach(port);
        const check = new EditorCheck(session, url, mode === "worker");
        await check.navigate();
        const ready = await check.step("ready", EditorCheck.readyScript(check.worker), 40);
        if (ready) {
            if (check.worker) {
                await check.refuseAudio();
            }

            await check.step("debugged an error", EditorCheck.kDebugger, 30);
            await check.step("answered a failed start once", EditorCheck.kFailedStart, 30);
        }

        if (ready && check.worker) {
            await check.followWorker();
        }

        if (ready) {
            await check.followShaders();
            await check.followEditor();
        }

        if (ready && check.worker) {
            await check.followTermination();
        }

        if (ready) {
            await check.followOutside();
        }

        if (ready && !check.worker) {
            await check.followContext();
        }

        // The errors that the page heard through "onError" join the log, since a runtime in a worker logs to a console of its own.
        if (session.failure) {
            const heard = await session.evaluate('JSON.stringify(typeof EditorCheckPage === "undefined" ? [] : EditorCheckPage.check.errors)');
            session.log.push("Errors of the page: " + (heard ?? "none"), ...check.failures);
        }

        const report = session.report();
        DevtoolsSession.print({ steps: report.steps, failure: report.failure, stalled: report.stalled, log: report.log });
    }
}

await EditorCheck.run(process.argv.slice(2));
