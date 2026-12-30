// Engine side of the Haylen web runtime, included before the generated module code. It runs where the WebAssembly module runs: on the page, next to the page side of `haylen-page.js`, or in the dedicated worker of the Worker mode, which `haylen-worker.js` starts and whose page side reaches it through messages. It holds what needs the memory and the exports of the module: the calls into the engine, the editor contract, the WebSockets of the app, the content store, the downloads, the user data, the mixer of the audio outputs, the pictures of videos and the pushes of the streams of plugins.
// The engine side lives in `Module.haylenRuntime`, the one object that the engine calls. It reads the options of the page from `Module.haylen` and never writes there, and it reaches the page side through `page`: the `HaylenPage` of `haylen-page.js` on the page, or a `HaylenPageLink` that posts each call to the page in the Worker mode.

// The calls into the exports of the engine and the copies of bytes in and out of wasm memory.
class HaylenEngineCalls {
    // Reserves wasm memory, which fails with the size instead of handing out the address 0 when the memory cannot grow that far.
    static allocate(size) {
        const address = Module._malloc(size);
        if (address === 0) {
            throw new Error("The app ran out of memory, since the page has no room for " + size + " more bytes that it hands the app. Load smaller files, or let go of what the app no longer uses.");
        }

        return address;
    }

    // Copies the bytes into wasm memory for the duration of a call that receives their address and their length.
    static withBytes(bytes, body) {
        const address = HaylenEngineCalls.allocate(Math.max(1, bytes.length));
        Module.HEAPU8.set(bytes, address);
        try {
            return body(address, bytes.length);
        } finally {
            Module._free(address);
        }
    }

    // Copies the buffers into wasm memory with a table of an address and a size for each, for the duration of a call that copies them into the engine.
    static withBuffers(buffers, body) {
        const addresses = buffers.map((buffer) => {
            const address = HaylenEngineCalls.allocate(Math.max(1, buffer.length));
            Module.HEAPU8.set(buffer, address);
            return address;
        });
        const table = HaylenEngineCalls.allocate(Math.max(1, buffers.length) * 8);
        addresses.forEach((address, index) => {
            Module.HEAPU32[(table >> 2) + index * 2] = address;
            Module.HEAPU32[(table >> 2) + index * 2 + 1] = buffers[index].length;
        });

        try {
            return body(table, buffers.length);
        } finally {
            addresses.forEach((address) => Module._free(address));
            Module._free(table);
        }
    }

    // Copies the buffers of a call out of the table in wasm memory that the engine hands over.
    static readBuffers(table, count) {
        const buffers = [];
        for (let index = 0; index < count; ++index) {
            const address = Module.HEAPU32[(table >> 2) + index * 2];
            buffers.push(Module.HEAPU8.slice(address, address + Module.HEAPU32[(table >> 2) + index * 2 + 1]));
        }

        return buffers;
    }

    // Calls an export of the engine with `ccall`, but with every string argument copied to the heap of the program for the duration of the call, because `ccall` copies strings onto its stack, which a large payload, such as the JSON of a result or the text of a long text area, would overflow.
    static callWithStrings(name, returns, types, values) {
        const owned = [];
        const args = values.map((value, index) => {
            if (types[index] !== "string") {
                return value;
            }

            const size = Module.lengthBytesUTF8(value) + 1;
            const address = HaylenEngineCalls.allocate(size);
            owned.push(address);
            Module.stringToUTF8(value, address, size);
            return address;
        });
        try {
            return Module.ccall(name, returns, types.map((type) => (type === "string" ? "number" : type)), args);
        } finally {
            owned.forEach((address) => Module._free(address));
        }
    }

    // Calls an export of the engine, where the type `buffers` stands for a list of byte buffers, which the export receives as the address of a table of an address and a size for each, and their count.
    static call(name, returns, types, values) {
        const at = types.indexOf("buffers");
        if (at < 0) {
            return HaylenEngineCalls.callWithStrings(name, returns, types, values);
        }

        const expanded = [...types.slice(0, at), "number", "number", ...types.slice(at + 1)];
        return HaylenEngineCalls.withBuffers(values[at], (table, count) => HaylenEngineCalls.callWithStrings(name, returns, expanded, [...values.slice(0, at), table, count, ...values.slice(at + 1)]));
    }

    // The error of a request of the editor contract, with the stable code of the contract.
    static failure(code, message) {
        return Object.assign(new Error(message), { code });
    }

    // The failure of a request in the form of the contract: one without a stable code, such as memory that cannot grow, takes the code `failed`.
    static describe(error) {
        return typeof error.code === "string" ? error : HaylenEngineCalls.failure("failed", error.message);
    }

    // Requests of the engine that fail answer -1 and keep the error as JSON `{code, message}`, which the function that reads the last error of their part of the engine returns.
    static checked(result, lastError) {
        if (result < 0) {
            const error = JSON.parse(Module.UTF8ToString(lastError()));
            throw HaylenEngineCalls.failure(error.code, error.message);
        }

        return result;
    }
}

// The editor contract, version 6 of `Module.haylen.editor.protocol`: the requests that the editor of the page side sends to the runtime. Every request gets an id and a promise, which resolves with the result and the id as `request` once the request completed, and rejects with an `Error` whose `code` is a stable code of the contract and whose message is a sentence for the person. The callbacks `onLog`, `onError`, `onStarted`, `onStopped`, `onReloaded`, `onLogPoint` and `onStats` carry what the app does by itself.
class HaylenEditorHost {
    static kProtocol = 6;

    constructor(runtime) {
        this.runtime = runtime;
        this.debugger = new HaylenDebugger(runtime);
        this.pending = new Map();
        this.nextRequest = 1;
        this.disposed = false;
        this.ending = null;
        this.starting = new Set();
        this.refusal = null;
    }

    request(method, params = {}) {
        return new Promise((resolve, reject) => {
            if (this.refusal !== null) {
                reject(HaylenEngineCalls.failure("failed", this.refusal));
                return;
            }

            this.starting.add(reject);
            this.runtime.whenReady(() => {
                this.starting.delete(reject);
                const request = this.nextRequest++;
                try {
                    if (this.disposed || this.ending) {
                        throw HaylenEngineCalls.failure("disposed", "The runtime was disposed of, so it takes no more requests.");
                    }

                    if (!HaylenEditorHost.kMethods.includes(method)) {
                        throw HaylenEngineCalls.failure("invalidRequest", "The editor has no request \"" + method + "\". It takes \"" + HaylenEditorHost.kMethods.join("\", \"") + "\".");
                    }

                    Promise.resolve(this[method](request, params)).then((result) => resolve({ request, ...result }), (error) => reject(HaylenEngineCalls.describe(error)));
                } catch (error) {
                    reject(HaylenEngineCalls.describe(error));
                }
            });
        });
    }

    // A runtime that cannot start fails the requests that wait for it and every later one with the reason.
    refuse(message) {
        this.refusal = message;
        for (const reject of this.starting) {
            reject(HaylenEngineCalls.failure("failed", message));
        }

        this.starting.clear();
    }

    // The answer of a request that waits for the engine, which the runtime sends once the frame that applied it or the start of the app it ran ended.
    completeRequest(request, ok, result) {
        const pending = this.pending.get(request);
        this.pending.delete(request);
        if (pending === undefined) {
            return;
        }

        if (!ok) {
            pending.reject(HaylenEngineCalls.failure(result.code, result.message));
            return;
        }

        pending.resolve(result);
    }

    // The player calls it once it ended, after a dispose.
    reportShutdown() {
        this.disposed = true;
        for (const pending of this.pending.values()) {
            pending.reject(HaylenEngineCalls.failure("disposed", "The runtime was disposed of before it answered the request."));
        }

        this.pending.clear();
        if (this.ending) {
            this.ending();
        }
    }

    // Starts a request whose answer the engine sends later, and forgets it when the start already fails.
    completeLater(request, start) {
        const completion = new Promise((resolve, reject) => this.pending.set(request, { resolve, reject }));
        try {
            start();
        } catch (error) {
            this.pending.delete(request);
            throw error;
        }

        return completion;
    }

    // What this runtime offers the editor, which `hello` answers.
    capabilities() {
        const editable = !this.runtime.options.release;
        const development = this.runtime.development;
        return {
            packageEditing: editable,
            developmentReload: editable && development,
            pause: true,
            console: true,
            inspection: true,
            cancellation: development,
            storageNamespaces: true,
            workerHosting: this.runtime.hostedInWorker,
            pluginModules: true,
            editorModules: true,
            engineModules: HaylenPluginLibraries.areLoadable(),
            debugging: development && !this.runtime.options.developmentServer,
        };
    }

    // The user data of the page: its storage namespace, or `null` for the default database, whether this tab holds it, and the sentence that tells why not.
    storage() {
        const userData = this.runtime.userData;
        const refusal = userData.refusal;
        return { namespace: userData.storageNamespace ?? null, available: refusal === "", reason: refusal === "" ? null : refusal };
    }

    static isBytes(value) {
        return value instanceof ArrayBuffer || ArrayBuffer.isView(value);
    }

    // A write carries its content as a string, which goes as UTF-8, or as bytes, an `ArrayBuffer` or a view of one.
    static encodeEdits(operations) {
        if (!Array.isArray(operations)) {
            throw HaylenEngineCalls.failure("invalidRequest", "The request \"edit\" needs its \"operations\" as a list, each a \"write\", a \"remove\" or a \"rename\".");
        }

        const buffers = [];
        const list = operations.map((operation) => {
            if (operation === null || typeof operation !== "object" || operation.op !== "write") {
                return operation;
            }

            const content = operation.content;
            if (typeof content === "string") {
                buffers.push(new TextEncoder().encode(content));
            } else if (HaylenEditorHost.isBytes(content)) {
                buffers.push(HaylenRuntime.view(content));
            } else {
                throw HaylenEngineCalls.failure("invalidRequest", "The write of \"" + operation.path + "\" needs its content as a string or as bytes.");
            }

            return { op: "write", path: operation.path, bytes: buffers.length - 1 };
        });
        return { json: JSON.stringify(list), buffers };
    }

    // The requests of the contract, each a method of this class by its name.
    static kMethods = ["hello", "edit", "clearFiles", "applyChanges", "run", "loadZip", "stop", "pause", "resume", "console", "dispose", "inspect", "plugins", "setLogPoints", "watchErrors", "errorStack", "scopes", "variables", "evaluate"];

    hello() {
        return { protocol: HaylenEditorHost.kProtocol, capabilities: this.capabilities(), storage: this.storage() };
    }

    // Applies a batch of `{op: "write", path, content}`, `{op: "remove", path}` and `{op: "rename", from, to}` as one change of the package, or none of them when one fails, and answers the revision of the package that it made.
    edit(request, params) {
        const { json, buffers } = HaylenEditorHost.encodeEdits(params.operations);
        const revision = HaylenEngineCalls.withBuffers(buffers, (table, count) => HaylenEngineCalls.checked(HaylenEngineCalls.callWithStrings("haylen_web_edit", "number", ["string", "number", "number"], [json, table, count]), Module._haylen_web_editor_error));
        return { revision };
    }

    // Stops the app and empties its package, for an app that the editor builds file by file before `run`.
    clearFiles() {
        return { revision: HaylenEngineCalls.checked(Module._haylen_web_clear_files(), Module._haylen_web_editor_error) };
    }

    // Applies every file that the edits changed since the last `applyChanges`, as one batch at the start of the next frame, and answers once that frame ended, with the revision it applied and the report of hot reload, or with a restart outside development.
    applyChanges(request) {
        return this.completeLater(request, () => HaylenEngineCalls.checked(Module._haylen_web_apply_changes(request), Module._haylen_web_editor_error));
    }

    // Starts the package from `source/main.lua` in place of the running app, and answers once it started, with the error that stopped its start, if any.
    run(request) {
        return this.completeLater(request, () => HaylenEngineCalls.checked(Module._haylen_web_run_files(request), Module._haylen_web_editor_error));
    }

    // Replaces the package with a zipped one, whose bytes are an `ArrayBuffer` or a view of one, and runs it.
    loadZip(request, params) {
        if (!HaylenEditorHost.isBytes(params.bytes)) {
            throw HaylenEngineCalls.failure("invalidRequest", "The request \"loadZip\" needs the zipped package in \"bytes\", as an ArrayBuffer or a view of one.");
        }

        return HaylenEngineCalls.withBytes(HaylenRuntime.view(params.bytes), (pointer, length) => this.completeLater(request, () => HaylenEngineCalls.checked(Module._haylen_web_load_zip(request, pointer, length), Module._haylen_web_editor_error)));
    }

    // Ends the app and leaves an empty canvas until the next run.
    stop() {
        return { revision: HaylenEngineCalls.checked(Module._haylen_web_stop(), Module._haylen_web_editor_error) };
    }

    // A paused app keeps its last frame on screen, sees the pause as a suspend and applies no changes until it resumes.
    pause() {
        Module._haylen_web_set_paused(1);
        return { paused: true };
    }

    resume() {
        Module._haylen_web_set_paused(0);
        return { paused: false };
    }

    // Runs a line of the developer console in the running app once the next frame runs.
    console(request, params) {
        return this.completeLater(request, () => HaylenEngineCalls.callWithStrings("haylen_web_console", null, ["number", "string"], [request, String(params.line)]));
    }

    // Replaces the web parts of the plugins that run on the page with the plugins of the request, which `HaylenPlugins.load` of the page side describes. In the Worker mode the bridge of the page answers it, since the web parts of plugins run on the page.
    plugins(request, params) {
        return this.runtime.page.plugins.load(params);
    }

    // Ends the runtime for good: the app stops, the player ends with its window and graphics device, the page side ends with its plugins, its audio contexts and all that it held of the document, and the user data reaches its database, whose lock the runtime then lets go, so the page can discard the frame or the worker that hosts the runtime. Every request after it fails with `disposed`. In the Worker mode the page ends its side and the worker once the worker answered.
    dispose() {
        const ended = new Promise((resolve) => {
            this.ending = resolve;
        });
        Module._haylen_web_dispose();
        const runtime = this.runtime;
        return ended
            .then(() => runtime.contextLoss.release())
            .then(() => (runtime.hostedInWorker ? undefined : runtime.page.release("disposed", "The runtime was disposed of, so it takes no more requests.")))
            .then(() => runtime.userData.save())
            .finally(() => runtime.userData.release())
            .then(() => ({ disposed: true }));
    }

    // Lists the values of the running app at a path of the inspector, such as `scenes.1`, without changing them.
    inspect(request, params) {
        return this.completeLater(request, () => HaylenEngineCalls.callWithStrings("haylen_web_inspect", null, ["number", "string"], [request, String(params.path || "")]));
    }

    // The requests of the debugger, which `HaylenDebugger` describes.
    setLogPoints(request, params) {
        return this.debugger.setLogPoints(params);
    }

    watchErrors(request, params) {
        return this.debugger.watchErrors(params);
    }

    errorStack() {
        return this.debugger.errorStack();
    }

    scopes(request, params) {
        return this.debugger.scopes(params);
    }

    variables(request, params) {
        return this.debugger.variables(params);
    }

    evaluate(request, params) {
        return this.debugger.evaluate(params);
    }
}

// The debugger of the editor contract, which speaks the Debug Adapter Protocol with the Lua debugger of the development session, by the same rules as an editor that attaches to `haylen app run`. A page cannot halt, so the editor sets log points, and looks at the stack that the last error left, at its values and at the globals while the app runs on or is paused. The debugger answers before the call into the engine returns.
class HaylenDebugger {
    constructor(runtime) {
        this.runtime = runtime;
        this.pending = new Map();
        this.nextMessage = 1;
    }

    // Code of the app may be running when the page asks, such as the call of a plugin that its web module answers, so the request reaches the debugger in a microtask, which runs between two frames.
    async ask(command, values) {
        await undefined;
        if (this.runtime.editor.disposed || this.runtime.editor.ending) {
            throw HaylenEngineCalls.failure("disposed", "The runtime was disposed of, so it takes no more requests.");
        }

        const seq = this.nextMessage++;
        const answer = new Promise((resolve, reject) => this.pending.set(seq, { resolve, reject }));
        try {
            const message = JSON.stringify({ seq, type: "request", command, arguments: values });
            HaylenEngineCalls.checked(HaylenEngineCalls.callWithStrings("haylen_web_debug", "number", ["string"], [message]), Module._haylen_web_editor_error);
        } catch (error) {
            this.pending.delete(seq);
            throw error;
        }

        return answer;
    }

    // Takes a message of the debugger: the answer of a request, or the message of a log point.
    receive(message) {
        if (message.type === "event") {
            if (message.event === "output" && message.body.source !== undefined) {
                const { source, line, output } = message.body;
                this.runtime.page.reportLogPoint({ path: source.path, line, message: output.replace(/\n$/, "") });
            }
            return;
        }

        const pending = this.pending.get(message.request_seq);
        this.pending.delete(message.request_seq);
        if (message.success) {
            pending.resolve(message.body);
        } else {
            pending.reject(HaylenEngineCalls.failure("failed", message.message));
        }
    }

    static require(holds, message) {
        if (!holds) {
            throw HaylenEngineCalls.failure("invalidRequest", message);
        }
    }

    static isWhole(value, least) {
        return Number.isInteger(value) && value >= least;
    }

    // Replaces the log points of the file at a package path, each `{line, message, condition, hitCount}`, and answers for each one whether it is set, or the reason why not. They stay for every app that runs after it, until another request for the file replaces them.
    async setLogPoints({ path, logPoints }) {
        HaylenDebugger.require(typeof path === "string" && path !== "", "The log points need the \"path\" of their file as a string, such as \"source/main.lua\".");
        HaylenDebugger.require(Array.isArray(logPoints), "The \"logPoints\" of a file are a list.");
        const breakpoints = logPoints.map((point) => {
            const { line, message, condition = "", hitCount = "" } = point ?? {};
            HaylenDebugger.require(HaylenDebugger.isWhole(line, 1), "A log point needs its \"line\" as a whole number from 1 on.");
            HaylenDebugger.require(typeof message === "string" && message !== "", "The log point of line " + line + " needs its \"message\" as a string that is not empty.");
            HaylenDebugger.require(typeof condition === "string", "The \"condition\" of the log point of line " + line + " is a Lua expression in a string.");
            HaylenDebugger.require(typeof hitCount === "string" || HaylenDebugger.isWhole(hitCount, 0), "The \"hitCount\" of the log point of line " + line + " is a whole number or a string such as \">= 5\".");
            return { line, logMessage: message, condition, hitCondition: String(hitCount) };
        });
        const answer = await this.ask("setBreakpoints", { source: { path }, breakpoints });
        return { logPoints: answer.breakpoints.map(({ line, verified, message }) => ({ line, set: verified, reason: message ?? null })) };
    }

    // Turns on or off that the debugger keeps the stack of every error that no protected call of the app catches, until the next one.
    async watchErrors({ watch }) {
        HaylenDebugger.require(typeof watch === "boolean", "The request \"watchErrors\" needs \"watch\" as a boolean.");
        await this.ask("setExceptionBreakpoints", { filters: watch ? ["uncaught"] : [] });
        return { watch };
    }

    // The message of the last error that left its stack, and its frames, the innermost first.
    async errorStack() {
        const { description } = await this.ask("exceptionInfo", { threadId: 1 });
        const { stackFrames } = await this.ask("stackTrace", { threadId: 1 });
        return { message: description, frames: stackFrames.map(({ id, name, source, line }) => ({ frame: id, function: name, path: source?.path ?? "", line })) };
    }

    // The locals, the upvalues and the globals of a frame of the last error, each with the reference that lists its values.
    async scopes({ frame }) {
        HaylenDebugger.require(HaylenDebugger.isWhole(frame, 1), "The request \"scopes\" needs the \"frame\" of a frame of \"errorStack\".");
        const { scopes } = await this.ask("scopes", { frameId: frame });
        return { scopes: scopes.map(({ name, variablesReference }) => ({ name: name.toLowerCase(), reference: variablesReference })) };
    }

    // The values inside a scope or a value, which the debugger reads without running code of the app.
    async variables({ reference, start = 0, count = 0 }) {
        HaylenDebugger.require(HaylenDebugger.isWhole(reference, 1), "The request \"variables\" needs the \"reference\" of a scope or of a value that holds more values.");
        HaylenDebugger.require(HaylenDebugger.isWhole(start, 0) && HaylenDebugger.isWhole(count, 0), "The \"start\" and the \"count\" of the request \"variables\" are whole numbers from 0 on.");
        const { variables } = await this.ask("variables", { variablesReference: reference, start, count });
        return { variables: variables.map(({ name, value, type, variablesReference }) => ({ name, value, type: type ?? null, reference: variablesReference })) };
    }

    // Runs an expression or a statement of the person in the app that plays, within the time limit of the debugger, in a frame of the last error or over the globals without a frame.
    async evaluate({ expression, frame }) {
        HaylenDebugger.require(typeof expression === "string" && expression.trim() !== "", "The request \"evaluate\" needs its \"expression\" as a string that is not empty.");
        HaylenDebugger.require(frame === undefined || HaylenDebugger.isWhole(frame, 1), "The \"frame\" of the request \"evaluate\" is a frame of \"errorStack\".");
        const { result, type, variablesReference } = await this.ask("evaluate", { expression, frameId: frame ?? 0 });
        return { value: result, type: type ?? null, reference: variablesReference };
    }
}

// The WebSockets that the app opened through `haylen.net`, by the id that the runtime gave them. Their events reach the app on its next frame.
class HaylenSockets {
    constructor() {
        this.open = new Map();
    }

    static report(id, name, types, values) {
        HaylenEngineCalls.callWithStrings(name, null, ["number", ...types], [id, ...values]);
    }

    connect(id, url, protocols) {
        let socket;
        try {
            socket = new WebSocket(url, protocols);
        } catch (error) {
            // An address the browser rejects fails later, like any connection that fails.
            setTimeout(() => {
                HaylenSockets.report(id, "haylen_web_socket_failed", ["string"], ["The WebSocket connection to \"" + url + "\" failed. " + String(error.message)]);
                HaylenSockets.report(id, "haylen_web_socket_closed", ["number", "string"], [1006, ""]);
            });
            return;
        }

        socket.binaryType = "arraybuffer";
        socket.onopen = () => HaylenSockets.report(id, "haylen_web_socket_opened", ["string"], [socket.protocol]);
        socket.onerror = () => {
            HaylenSockets.report(id, "haylen_web_socket_failed", ["string"], ["The WebSocket connection to \"" + url + "\" failed. A browser hides the reason from the app, and its console may show it."]);

            // Every browser sends the close event of a failed connection in the task of its error, besides WebKit, which sends none for a port that it blocks.
            setTimeout(() => {
                if (this.open.get(id) === socket && socket.readyState === WebSocket.CLOSED) {
                    this.finish(id, 1006, "");
                }
            });
        };
        socket.onclose = (event) => this.finish(id, event.code, event.reason);
        socket.onmessage = (event) => HaylenSockets.receive(id, event.data);
        this.open.set(id, socket);
    }

    finish(id, code, reason) {
        this.open.delete(id);
        HaylenSockets.report(id, "haylen_web_socket_closed", ["number", "string"], [code, reason]);
    }

    static receive(id, data) {
        const binary = typeof data !== "string";
        const bytes = binary ? new Uint8Array(data) : new TextEncoder().encode(data);
        HaylenEngineCalls.withBytes(bytes, (pointer, length) => HaylenSockets.report(id, "haylen_web_socket_received", ["number", "number", "number"], [pointer, length, binary ? 1 : 0]));
    }

    // A socket that closed is gone before the app sees its close event, and what the app sends in between is dropped like the browser drops data sent while closing.
    send(id, bytes, binary) {
        const socket = this.open.get(id);
        if (socket) {
            socket.send(binary ? bytes : new TextDecoder().decode(bytes));
        }
    }

    // The bytes the browser still holds to send, which a socket that closed or was never kept has none of.
    bufferedAmount(id) {
        const socket = this.open.get(id);
        return socket ? socket.bufferedAmount : 0;
    }

    // A socket whose address the browser rejected was never kept, so there is nothing to close.
    close(id, code, reason) {
        const socket = this.open.get(id);
        if (socket) {
            socket.close(code, reason);
        }
    }

    // Ends a socket the app let go of, without reporting anything more.
    release(id) {
        const socket = this.open.get(id);
        if (socket) {
            socket.onopen = socket.onmessage = socket.onerror = socket.onclose = null;
            socket.close();
            this.open.delete(id);
        }
    }
}

// The side modules of the engine parts of plugins that a page hands the dynamic runtime of the web SDK as `Module.haylen.pluginLibraries`, each `{id, url, entry, processEntry, chooses, parameters}`, which `haylen plugin package` writes for the web. The runtime downloads each one into the folder of the plugins, where the preload plugin of Emscripten compiles it, and writes the list that `--plugins` names with an item for each entry of a module, the plugin of the engine scope and the plugin of the process scope with the services that `chooses` names for it, each with the values of the `parameters` of the plugin, so the player loads them as the desktop player loads the libraries of plugins. The list leaves out a module that does not download or compile, and the app does not load, with the reason on its screen, while the runtime goes on. A runtime that links its plugins in loads no side module, and its player stops the start with a sentence that says so. The request `plugins` of the editor contract loads the engine parts of a project the same way while the page runs, for the next app that runs.
class HaylenPluginLibraries {
    static kFolder = "/haylen-plugins";
    static kList = "/haylen-plugins/plugins.json";
    static kEditorList = "/haylen-plugins/editor-plugins.json";

    constructor(runtime) {
        this.runtime = runtime;
        // The path of the module that each plugin of the editor loaded last, by the id of the plugin.
        this.paths = new Map();
        this.nextVersion = 1;
    }

    // The start of the app waits until every module downloaded and compiled, or failed.
    prepare(libraries) {
        Module.preRun.push(() => {
            FS.mkdirTree(HaylenPluginLibraries.kFolder);
            this.runtime.holdStart("haylen-plugin-libraries", "the engine parts of the plugins");
            Promise.all(libraries.map((library) => this.preload(library)))
                .then((lists) => FS.writeFile(HaylenPluginLibraries.kList, JSON.stringify({ plugins: lists.flat() })))
                .finally(() => this.runtime.releaseStart("haylen-plugin-libraries", "the engine parts of the plugins"));
        });
    }

    async preload(library) {
        let bytes;
        try {
            bytes = new Uint8Array(await (await HaylenDownloads.request(library.url)).arrayBuffer());
        } catch (error) {
            this.runtime.refuseDownload(library.url, error.message, library.id);
            return [];
        }

        let path;
        try {
            path = await HaylenPluginLibraries.compile(HaylenPluginLibraries.kFolder, library.id, bytes);
        } catch (error) {
            this.runtime.refuseApp({ message: error.message });
            return [];
        }

        const parameters = library.parameters ?? {};
        const plugins = [];
        if (library.entry !== undefined) {
            plugins.push({ id: library.id, library: path, entry: library.entry, scope: "engine", chooses: [], parameters });
        }
        if (library.processEntry !== undefined) {
            plugins.push({ id: library.id, library: path, entry: library.processEntry, scope: "process", chooses: library.chooses ?? [], parameters });
        }
        return plugins;
    }

    // Whether this runtime loads side modules, which only the dynamic runtime does.
    static areLoadable() {
        return Module._haylen_web_loads_plugins() === 1;
    }

    // Loads the engine parts of the plugins of the editor, each `{id, module, parameters}` with the bytes of its side module, in place of those of the list before it, for the next app that runs. A runtime that links its plugins in fails with `unsupported` unless the list is empty.
    async load(plugins) {
        if (!HaylenPluginLibraries.areLoadable()) {
            if (plugins.length === 0) {
                return;
            }

            throw HaylenEngineCalls.failure("unsupported", "This runtime cannot load the engine part of the plugin \"" + plugins[0].id + "\", since it links its plugins in. Serve the dynamic runtime, which \"haylen sdk build --target web --dynamic-runtime\" builds.");
        }

        const items = [];
        for (const { id, module, parameters } of plugins) {
            items.push({ id, library: await this.store(id, module), entry: "haylen_plugin_" + id.replaceAll("-", "_"), scope: "engine", chooses: [], parameters });
        }

        FS.mkdirTree(HaylenPluginLibraries.kFolder);
        FS.writeFile(HaylenPluginLibraries.kEditorList, JSON.stringify({ plugins: items }));
        HaylenEngineCalls.checked(HaylenEngineCalls.callWithStrings("haylen_web_use_plugins", "number", ["string"], [HaylenPluginLibraries.kEditorList]), Module._haylen_web_editor_error);
    }

    // Compiles a side module and answers its path. A loaded module never leaves the program and is known by its path, so a module that changed takes a folder of its own, while the same bytes keep the module that loaded before.
    async store(id, module) {
        const known = this.paths.get(id);
        if (known !== undefined && HaylenPluginLibraries.areEqual(FS.readFile(known), module)) {
            return known;
        }

        const folder = HaylenPluginLibraries.kFolder + "/" + this.nextVersion++;
        FS.mkdirTree(folder);
        const path = await HaylenPluginLibraries.compile(folder, id, module);
        this.paths.set(id, path);
        return path;
    }

    // Writes the bytes of a side module into the folder, where the preload plugin of Emscripten compiles them, and answers its path.
    static async compile(folder, id, module) {
        const name = "libhaylen-plugin-" + id + ".so";
        try {
            await FS.preloadFile(folder, name, module, true, false);
        } catch (error) {
            console.debug("The browser refused the side module of the plugin \"" + id + "\": " + (error.message || error));
            throw HaylenEngineCalls.failure("failed", "The engine part of the plugin \"" + id + "\" could not be loaded, since its side module is damaged or was not built for this version of Haylen. Build it again with \"haylen plugin package --target web\".");
        }

        return folder + "/" + name;
    }

    static areEqual(first, second) {
        return first.length === second.length && first.every((byte, place) => byte === second[place]);
    }
}

// One stream of a `HaylenWebTransportSession`, by the ID that the session gave it. The browser opens a stream of this side a moment after the app asked for it, so everything the app does with the stream runs after its opening, in order.
class HaylenWebTransportStream {
    constructor(session, id, opening) {
        this.session = session;
        this.id = id;
        this.writer = null;
        this.reader = null;
        this.opening = opening.then((ends) => this.start(ends));
        this.opening.catch((error) => session.failUnlessOver(error));
    }

    // Takes the writing and the reading ends of the stream, either of which a stream of one direction lacks.
    start({ writable, readable }) {
        if (writable !== undefined) {
            this.writer = writable.getWriter();
            this.writer.closed.catch((error) => this.stop(error));
        }
        if (readable !== undefined) {
            this.reader = readable.getReader();
            this.read();
        }
    }

    // The reads end with the stream, with the session or once the app gave the stream up.
    read() {
        this.reader.read().then(
            ({ value, done }) => {
                if (!this.session.has(this)) {
                    return;
                }

                if (done) {
                    this.session.report("haylen_web_transport_finished", ["number"], [this.id]);
                    this.reader = null;
                    this.endWhenDone();
                    return;
                }

                HaylenEngineCalls.withBuffers([value], (table, count) => this.session.report("haylen_web_transport_received", ["number", "number", "number"], [this.id, table, count]));
                this.read();
            },
            (error) => this.loseReading(error),
        );
    }

    // The server gave up its writing.
    loseReading(error) {
        if (!this.session.has(this)) {
            return;
        }

        if (HaylenWebTransportStream.isOfStream(error)) {
            this.session.report("haylen_web_transport_reset", ["number", "number"], [this.id, error.streamErrorCode ?? 0]);
            this.reader = null;
            this.endWhenDone();
            return;
        }

        this.session.failUnlessOver(error);
    }

    // The server reads the stream no longer.
    stop(error) {
        if (this.writer === null || !this.session.has(this)) {
            return;
        }

        if (HaylenWebTransportStream.isOfStream(error)) {
            this.session.report("haylen_web_transport_stopped", ["number", "number"], [this.id, error.streamErrorCode ?? 0]);
            this.writer = null;
            this.endWhenDone();
            return;
        }

        this.session.failUnlessOver(error);
    }

    // Bytes for a stream that ended are dropped, since its events tell the app.
    write(bytes) {
        this.session.buffered += bytes.length;
        const written = this.opening.then(() => this.writer?.write(bytes));
        written.then(
            () => this.settle(bytes.length),
            (error) => {
                this.settle(bytes.length);
                this.stop(error);
            },
        );
    }

    settle(size) {
        this.session.buffered -= size;
    }

    finish() {
        this.opening.then(() => this.writer?.close()).then(
            () => {
                this.writer = null;
                this.endWhenDone();
            },
            (error) => this.stop(error),
        );
    }

    // The bytes that wait are dropped, and the server hears the code in both directions.
    reset(code) {
        this.session.remove(this);
        const reason = new WebTransportError("", { source: "stream", streamErrorCode: code });
        this.opening.then(() => Promise.all([this.writer?.abort(reason), this.reader?.cancel(reason)])).catch((error) => this.session.failUnlessOver(error));
    }

    endWhenDone() {
        if (this.writer === null && this.reader === null) {
            this.session.remove(this);
        }
    }

    // The errors of a stream alone carry the application error code of the server.
    static isOfStream(error) {
        return error instanceof WebTransportError && error.source === "stream";
    }
}

// One WebTransport session of the page, which reports its events by the ID of its connection of `WebTransports.cpp` until it ends or the app lets it go. Its streams take IDs of their own, since a browser keeps those of the wire to itself.
class HaylenWebTransportSession {
    static kStatsMilliseconds = 1000;

    constructor(owner, id, url, transport) {
        this.owner = owner;
        this.id = id;
        this.url = url;
        this.transport = transport;
        this.streams = new Map();
        this.nextStream = 1;
        this.lastOpening = { bidirectional: Promise.resolve(), unidirectional: Promise.resolve() };
        this.datagrams = null;
        this.timer = null;
        this.buffered = 0;
        transport.closed.then(
            (info) => this.end(info.closeCode ?? 0, info.reason ?? ""),
            (error) => this.fail("The WebTransport session with \"" + url + "\" failed. " + String(error.message)),
        );
        transport.ready.then(
            () => this.start(),
            (error) => this.fail("The WebTransport session with \"" + url + "\" did not open. " + String(error.message)),
        );
    }

    report(name, types, values) {
        HaylenEngineCalls.callWithStrings(name, null, ["number", ...types], [this.id, ...values]);
    }

    isOpen() {
        return this.owner.open.get(this.id) === this;
    }

    // Whether the stream still reports, which it no longer does once the app gave it up or the session ended.
    has(stream) {
        return this.isOpen() && this.streams.get(stream.id) === stream;
    }

    remove(stream) {
        this.streams.delete(stream.id);
    }

    // Once the session is ready, it reports the room of its datagrams and takes what the server sends.
    start() {
        if (!this.isOpen()) {
            return;
        }

        const { datagrams, incomingBidirectionalStreams, incomingUnidirectionalStreams } = this.transport;
        this.datagrams = (typeof datagrams.createWritable === "function" ? datagrams.createWritable() : datagrams.writable).getWriter();
        this.report("haylen_web_transport_opened", ["number"], [datagrams.maxDatagramSize]);
        this.take(datagrams.readable.getReader(), (data) => this.hearDatagram(data));
        this.take(incomingBidirectionalStreams.getReader(), (stream) => this.addRemote(stream, true));
        this.take(incomingUnidirectionalStreams.getReader(), (stream) => this.addRemote({ readable: stream }, false));
        if (typeof this.transport.getStats === "function") {
            this.timer = setInterval(() => this.measure(), HaylenWebTransportSession.kStatsMilliseconds);
        }
    }

    // Hands over everything that the reader reads until the session ends.
    take(reader, use) {
        reader.read().then(
            ({ value, done }) => {
                if (done || !this.isOpen()) {
                    return;
                }

                use(value);
                this.take(reader, use);
            },
            (error) => this.failUnlessOver(error),
        );
    }

    hearDatagram(data) {
        HaylenEngineCalls.withBuffers([data], (table, count) => this.report("haylen_web_transport_datagram", ["number", "number"], [table, count]));
    }

    // The server opened a stream, whose bytes follow the event that names it. The stream is known before the event, so an app that gives it up as it hears of it finds it.
    addRemote(ends, bidirectional) {
        const id = this.nextStream++;
        this.streams.set(id, new HaylenWebTransportStream(this, id, Promise.resolve(ends)));
        this.report("haylen_web_transport_stream_opened", ["number", "number"], [id, bidirectional ? 1 : 0]);
    }

    // The streams of one direction open in the order the app asked for them, each waiting until the server allows it.
    openStream(bidirectional) {
        const id = this.nextStream++;
        const options = { waitUntilAvailable: true };
        const direction = bidirectional ? "bidirectional" : "unidirectional";
        const opening = this.lastOpening[direction].then(async () => (bidirectional ? this.transport.createBidirectionalStream(options) : { writable: await this.transport.createUnidirectionalStream(options) }));
        this.lastOpening[direction] = opening;
        this.streams.set(id, new HaylenWebTransportStream(this, id, opening));
        return id;
    }

    sendDatagram(bytes) {
        this.datagrams?.write(bytes).catch((error) => this.failUnlessOver(error));
    }

    // The round trip is the smoothed one of the session, which the browser reports in milliseconds.
    measure() {
        this.transport.getStats().then(
            (stats) => {
                if (this.isOpen() && stats.smoothedRtt !== undefined) {
                    this.report("haylen_web_transport_measured", ["number"], [stats.smoothedRtt / 1000]);
                }
            },
            (error) => this.failUnlessOver(error),
        );
    }

    // An error that the transport raises for its own end reaches the app through its `closed` promise, and one of a stream belongs to a stream that is over, so only any other error fails the session here.
    failUnlessOver(error) {
        if (!(error instanceof WebTransportError)) {
            this.fail("The WebTransport session with \"" + this.url + "\" failed. " + String(error.message));
        }
    }

    end(code, reason) {
        if (this.isOpen()) {
            this.close(0, "");
            this.report("haylen_web_transport_closed", ["number", "string"], [code, reason]);
        }
    }

    fail(message) {
        if (this.isOpen()) {
            this.report("haylen_web_transport_failed", ["string"], [message]);
            this.end(0, "");
        }
    }

    // Closes the session, which reports nothing more.
    close(closeCode, reason) {
        this.owner.open.delete(this.id);
        this.streams.clear();
        clearInterval(this.timer);
        this.transport.close({ closeCode, reason });
    }
}

// The WebTransport sessions that the app opened through `haylen.net`, by the ID that `WebTransports.cpp` gave them, which the runtime opens itself on the page as in the Worker mode, since browsers offer WebTransport to workers too. Their events reach the app on its next frame.
class HaylenWebTransports {
    constructor() {
        this.open = new Map();
    }

    // The bytes of a SHA-256 hash that the app gave in hexadecimal.
    static toBytes(hash) {
        const bytes = new Uint8Array(hash.length / 2);
        for (let index = 0; index < bytes.length; ++index) {
            bytes[index] = parseInt(hash.substring(index * 2, index * 2 + 2), 16);
        }

        return bytes;
    }

    // An address that the browser refuses fails the session after the call that opens it returns, like any session that fails, and the session then closes. The engine opens no session in a browser without WebTransport, whose platform provides no WebTransport client.
    connect(id, url, hashes) {
        const options = hashes.length === 0 ? {} : { serverCertificateHashes: hashes.map((hash) => ({ algorithm: "sha-256", value: HaylenWebTransports.toBytes(hash) })) };
        let transport;
        try {
            transport = new WebTransport(url, options);
        } catch (error) {
            queueMicrotask(() => HaylenWebTransports.refuse(id, "The browser refused the WebTransport address \"" + url + "\". " + String(error.message)));
            return;
        }

        this.open.set(id, new HaylenWebTransportSession(this, id, url, transport));
    }

    static refuse(id, message) {
        HaylenEngineCalls.callWithStrings("haylen_web_transport_failed", null, ["number", "string"], [id, message]);
        HaylenEngineCalls.callWithStrings("haylen_web_transport_closed", null, ["number", "number", "string"], [id, 0, ""]);
    }

    // Answers the ID of the new stream, or -1 once the session ended.
    openStream(id, bidirectional) {
        return this.open.get(id)?.openStream(bidirectional) ?? -1;
    }

    // What the app does with a session or a stream that ended finds nothing, since their events tell the app.
    write(id, stream, bytes) {
        this.open.get(id)?.streams.get(stream)?.write(bytes);
    }

    finish(id, stream) {
        this.open.get(id)?.streams.get(stream)?.finish();
    }

    reset(id, stream, code) {
        this.open.get(id)?.streams.get(stream)?.reset(code);
    }

    sendDatagram(id, bytes) {
        this.open.get(id)?.sendDatagram(bytes);
    }

    getBufferedAmount(id) {
        return this.open.get(id)?.buffered ?? 0;
    }

    close(id, code, reason) {
        this.open.get(id)?.close(code, reason);
    }
}

// The content store of a protected release keeps downloaded content in the private file system of the origin through the worker of `haylen-content-store.js`, so a later visit finds it there. The runtime writes the small files of the store, its state, journal, manifests, shard indexes and staged records, to `/content-store` and hands every change to the worker in order, while segments stay with the worker and come in by range when the runtime asks for them. A browser without the private file system, or a store that another tab of the same app holds, leaves the downloads in memory for the visit.
class HaylenContentStoreLink {
    constructor(runtime) {
        this.runtime = runtime;
        this.worker = null;
        this.space = 0;
        this.unwrittenBytes = 0;
        this.opened = false;
        this.refused = false;
        this.nextId = 1;
        this.replies = new Map();
        this.reading = new Set();
    }

    post(message, transfer) {
        if (this.worker) {
            this.worker.postMessage(message, transfer || []);
        }
    }

    ask(message) {
        return new Promise((resolve) => {
            const id = this.nextId++;
            this.replies.set(id, resolve);
            this.worker.postMessage({ ...message, id });
        });
    }

    static deliver(id, bytes) {
        HaylenEngineCalls.withBytes(bytes || new Uint8Array(0), (pointer, length) => Module._haylen_web_store_received(id, pointer, length, bytes ? 1 : 0));
    }

    // Ends a read with what the worker found, or with nothing.
    finishRead(id, bytes) {
        this.reading.delete(id);
        HaylenContentStoreLink.deliver(id, bytes);
    }

    // The store stops keeping the downloads of the visit, which stay in memory, once with the reason.
    refuse(quota, reason, warning) {
        if (this.refused) {
            return;
        }

        this.refused = true;
        console.warn(warning + reason);
        HaylenEngineCalls.callWithStrings("haylen_web_store_refused", null, ["number", "string"], [quota ? 1 : 0, reason]);
    }

    // A worker that fails to load or stops on an error ends the store: what waits for it fails, the reads find nothing, and the downloads that follow stay in memory, as the store had refused them.
    stop(reason) {
        this.worker.terminate();
        this.worker = null;
        this.unwrittenBytes = 0;

        for (const resolve of this.replies.values()) {
            resolve({ ok: false, message: reason });
        }

        this.replies.clear();

        for (const id of [...this.reading]) {
            this.finishRead(id, null);
        }

        if (this.opened) {
            this.refuse(false, reason, "The worker of the content store stopped, so the downloads of this visit stay in memory: ");
        }
    }

    receive(message) {
        if (message.op === "read") {
            this.finishRead(message.id, message.ok ? message.bytes : null);
            return;
        }

        if (this.replies.has(message.id)) {
            this.replies.get(message.id)(message);
            this.replies.delete(message.id);
            return;
        }

        if (!message.ok) {
            this.refuse(message.quota, message.message, "The browser did not keep a change of the downloaded content, so it keeps the content it held before: ");
        }

        if (message.op === "estimate" && message.ok) {
            this.space = message.available;
        }

        if (message.op === "append") {
            this.unwrittenBytes -= message.size;
        }
    }

    async open(identifier) {
        if (!navigator.storage || !navigator.storage.getDirectory || typeof Worker === "undefined") {
            console.warn("This browser keeps no files for the page, so downloaded content downloads again on the next visit.");
            return;
        }

        this.worker = new Worker(this.runtime.page.contentStoreAddress());
        this.worker.onerror = (event) => {
            event.preventDefault();
            this.stop(event.message || "Its script did not load.");
        };
        this.worker.onmessage = (event) => this.receive(event.data);
        const store = await this.ask({ op: "open", identifier });
        if (!store.ok) {
            console.warn(store.held ? "Another tab of this site holds the downloaded content of the app, so this visit keeps its downloads in memory. Close the other tab and load this page again to keep them." : "The browser did not open the downloaded content of the app, so this visit keeps its downloads in memory: " + store.message);
            if (this.worker) {
                this.worker.terminate();
                this.worker = null;
            }

            return;
        }

        this.opened = true;
        FS.mkdirTree("/content-store");

        for (const file of store.files) {
            const folder = file.name.includes("/") ? "/content-store/" + file.name.slice(0, file.name.lastIndexOf("/")) : "/content-store";
            FS.mkdirTree(folder);
            FS.writeFile("/content-store/" + file.name, file.bytes, { canOwn: true });
        }

        FS.writeFile("/content-store/.segments", JSON.stringify(store.segments));
        this.space = store.available;

        if (navigator.storage.persist) {
            navigator.storage.persist().catch((error) => console.warn("The browser did not make the downloaded content of the page persistent: " + error.message));
        }
    }

    write(name, bytes) {
        this.post({ op: "write", name, bytes }, [bytes.buffer]);
        this.post({ op: "estimate" });
    }

    // The room of the origin is estimated again after each whole file, such as every state the store commits, and not after each record a download appends, which would hold the queue of the worker up.
    append(name, bytes) {
        if (this.worker) {
            this.unwrittenBytes += bytes.length;
        }

        this.post({ op: "append", name, bytes, size: bytes.length }, [bytes.buffer]);
    }

    // The bytes of appends that the worker has not written yet, which downloads keep within a bound.
    unwritten() {
        return this.unwrittenBytes;
    }

    // Whether the files of the store live in the browser, or the downloads of the visit stay in memory.
    isPersistent() {
        return this.worker !== null;
    }

    flush(name) {
        this.post({ op: "flush", name });
    }

    truncate(name, size) {
        this.post({ op: "truncate", name, size });
    }

    remove(name) {
        this.post({ op: "remove", name });
    }

    read(id, name, offset, size) {
        if (this.worker) {
            this.reading.add(id);
            this.worker.postMessage({ op: "read", id, name, offset, size });
        } else {
            setTimeout(() => HaylenContentStoreLink.deliver(id, null), 0);
        }
    }

    available() {
        return this.worker ? this.space : 0;
    }
}

// The downloads that the runtime follows. A page that leaves the WebAssembly module to the runtime, neither instantiating it with `Module.instantiateWasm` nor handing it compiled as `Module.haylen.wasmModule`, such as the default shell of C++ apps, sees the module, the files that the build preloads and the package of `packageUrl` download through `onLoadProgress({loaded, total})`. The `total` is 0 while the size of a download is unknown, which is the case of a compressed response, since it tells only its compressed length.
class HaylenDownloads {
    constructor(runtime) {
        this.runtime = runtime;
        this.downloads = new Map();
    }

    // A download counts from the moment it starts, with a size that stays unknown until its response tells it, so the total never grows under a bar that already shows a percentage. Nothing reports while the runtime follows no download.
    report() {
        const downloads = [...this.downloads.values(), ...Object.values(Module.dataFileDownloads || {})];
        if (downloads.length === 0) {
            return;
        }

        let loaded = 0;
        let total = 0;
        let known = true;
        for (const download of downloads) {
            loaded += download.loaded;
            total += download.total;
            known = known && download.total > 0;
        }

        this.runtime.page.reportLoadProgress({ loaded, total: known ? total : 0 });
    }

    // Follows a download that the engine makes itself, which tells its bytes.
    follow(name, loaded, total) {
        const known = this.downloads.get(name);
        if (known !== undefined && known.loaded === loaded && known.total === total) {
            return;
        }

        this.downloads.set(name, { loaded, total, ended: loaded >= total });
        this.report();
    }

    static track(download, response, downloads) {
        const length = Number(response.headers.get("Content-Length"));
        download.total = !response.headers.get("Content-Encoding") && length > 0 ? length : 0;
        const reader = response.body.getReader();
        const body = new ReadableStream({
            async pull(controller) {
                const { done, value } = await reader.read();

                if (done) {
                    controller.close();
                    return;
                }

                download.loaded += value.length;
                downloads.report();
                controller.enqueue(value);
            },
        });
        return new Response(body, { headers: response.headers });
    }

    // Asks for a file and fails with the status of a response that is not right. The failure of a request without a response never carries the text of the browser, which may hold the whole address.
    static async request(url, options = {}) {
        let response;
        try {
            response = await fetch(url, options);
        } catch {
            throw new Error("The server did not answer, or it does not let this page read the file");
        }

        if (!response.ok) {
            throw new Error(("The server answered " + response.status + " " + response.statusText).trim());
        }

        return response;
    }

    // Downloads a file, following its progress, and returns what `read` makes of it, by default its bytes. One that starts once every earlier download ended counts from the start again, without the bytes of those before it.
    async fetch(url, read = (response) => response.arrayBuffer()) {
        if ([...this.downloads.values()].every((download) => download.ended)) {
            this.downloads.clear();
        }

        const download = { loaded: 0, total: 0, ended: false };
        this.downloads.set(url, download);
        try {
            const response = await HaylenDownloads.request(url);
            return await read(HaylenDownloads.track(download, response, this));
        } finally {
            download.ended = true;
        }
    }

    // Emscripten tells about every chunk of the files that the build preloads through `Module.setStatus`, with the sizes in `Module.dataFileDownloads`, and a status function of the page still hears it.
    followStatus() {
        const pageStatus = Module.setStatus;
        Module.setStatus = (text) => {
            this.report();

            if (pageStatus) {
                pageStatus(text);
            }
        };
    }

    // Instantiates the module that the page compiled, or compiles it while it downloads with progress. The page and the runtime let go of the module once it runs.
    instantiateModule() {
        if (Module.instantiateWasm) {
            return;
        }

        Module.instantiateWasm = (imports, receive) => {
            const { wasmModule } = this.runtime.options;
            delete this.runtime.options.wasmModule;
            const address = wasmModule === undefined ? findWasmBinary() : null;
            const compiled = wasmModule === undefined ? this.fetch(address, HaylenDownloads.compile) : Promise.resolve(wasmModule);
            compiled
                .then((module) => WebAssembly.instantiate(module, imports).then((instance) => receive(instance, module)))
                .catch((error) => this.runtime.refuseStart("The WebAssembly module " + (address === null ? "that the page handed over" : "\"" + address + "\"") + " did not load: " + error.message + ". Update the browser, or upload every file of the runtime again."));
        };
    }

    // Some servers answer the module with another type than the one that the browser compiles from a stream.
    static compile(response) {
        return WebAssembly.compileStreaming(new Response(response.body, { headers: { "Content-Type": "application/wasm" } }));
    }

    // Downloads the zipped package of `packageUrl` next to the module, as the runtime loads, and writes it before the app starts. Without it the app does not load, with the reason on its screen, while the runtime goes on.
    downloadPackage(url) {
        const download = this.fetch(url).then((buffer) => ({ buffer }), (error) => ({ error }));
        Module.preRun.push(() => {
            this.runtime.holdStart("haylen-package", "the package");
            download
                .then(({ buffer, error }) => {
                    if (error === undefined) {
                        FS.writeFile(HaylenRuntime.kPackage, new Uint8Array(buffer), { canOwn: true });
                    } else {
                        this.runtime.refuseDownload(url, error.message);
                    }
                })
                .finally(() => this.runtime.releaseStart("haylen-package", "the package"));
        });
    }
}

// The files of the shader packages of 3D that the SDK of the web keeps next to the runtime script, which `PageShaderFiles.cpp` asks for by their names: an index for each graphics API and the files with the code that it names. A page downloads each file once, the first time the engine asks for it, and keeps its bytes for every app that it plays. A page whose package brings its own shaders of 3D, such as the site of an app, never asks for one.
class HaylenShaderFiles {
    static kStates = { waiting: 0, arrived: 1, failed: 2 };

    constructor(runtime) {
        this.runtime = runtime;
        this.files = new Map();
    }

    request(name, version) {
        let file = this.files.get(name);
        if (file === undefined) {
            file = { state: HaylenShaderFiles.kStates.waiting, bytes: null, failure: null };
            this.files.set(name, file);
            this.download(file, name, version);
        }

        return file.state;
    }

    // The index keeps its name in every build, so the browser asks the server whether its copy is still the newest, and it is too small to show in the progress of the page. Every other file takes the version of its content into its address.
    async download(file, name, version) {
        let address = name;
        try {
            address = this.runtime.page.runtimeFile(name);
            if (version !== "" && !address.includes("?")) {
                address += "?v=" + version;
            }

            const bytes = version === "" ? (await HaylenDownloads.request(address, { cache: "no-cache" })).arrayBuffer() : this.runtime.downloads.fetch(address);
            file.bytes = new Uint8Array(await bytes);
            file.state = HaylenShaderFiles.kStates.arrived;
        } catch (error) {
            file.failure = { address: HaylenRuntime.absoluteAddress(address), reason: error.message };
            file.state = HaylenShaderFiles.kStates.failed;
        }
    }

    size(name) {
        return this.files.get(name).bytes.length;
    }

    read(name, offset, pointer, size) {
        Module.HEAPU8.set(this.files.get(name).bytes.subarray(offset, offset + size), pointer);
    }

    failure(name) {
        return this.files.get(name).failure;
    }

    forgetFailures() {
        for (const [name, file] of this.files) {
            if (file.state === HaylenShaderFiles.kStates.failed) {
                this.files.delete(name);
            }
        }
    }
}

// User data lives in IndexedDB under `/persistent`, loaded before the app starts so saves are there on the first frame. A page that names `Module.haylen.storageNamespace`, such as an editor that plays many projects, keeps the user data of each namespace in a database of its own, named after its folder `/persistent/<namespace>`, so projects never see each other's data and a page loads only the namespace it plays.
// The user data of a database belongs to the one tab of the site that holds the lock of the Web Locks API named after its folder, so two tabs never write over each other's data. A page whose database another tab holds keeps no user data: the storage of its apps holds no file and refuses every write with `refusal`, which `hello` reports too. The lock lasts until the runtime ends or the page goes away.
// Each app group that `Module.haylen.appGroups` lists, which the web backend takes from `storage.appGroups` of `haylen.json`, is a database of its own in the folder `/groups/<group>`, which every app of the site that lists the group shares, loaded before the app starts under a lock of its own, since IndexedDB answers only asynchronously.
// Each database loads and saves on its own, so a failure of one leaves the others as they are.
class HaylenUserData {
    static kNamespace = /^[A-Za-z0-9][A-Za-z0-9._-]{0,254}$/;
    static kGroup = /^[A-Za-z0-9][A-Za-z0-9._-]{0,127}$/;
    // A browser may lose the connection of a page to its databases, such as Safari while the page is in the background, and every call over that connection then fails, so a database that failed gets one more try over a new one.
    static kTries = 2;

    constructor(runtime, storageNamespace, appGroups) {
        if (storageNamespace !== undefined && (typeof storageNamespace !== "string" || !HaylenUserData.kNamespace.test(storageNamespace))) {
            throw new Error("The field \"Module.haylen.storageNamespace\" must be 1 to 255 letters, digits, dots, dashes or underscores, starting with a letter or a digit.");
        }
        if (appGroups !== undefined && (!Array.isArray(appGroups) || !appGroups.every((group) => typeof group === "string" && HaylenUserData.kGroup.test(group)))) {
            throw new Error("The field \"Module.haylen.appGroups\" must be a list of app groups, each 1 to 128 letters, digits, dots, dashes or underscores, starting with a letter or a digit.");
        }

        this.runtime = runtime;
        this.storageNamespace = storageNamespace;
        this.root = storageNamespace === undefined ? "/persistent" : "/persistent/" + storageNamespace;
        this.lastSave = Promise.resolve();
        this.nextSave = null;
        this.lock = "haylen-user-data:" + this.root;
        this.held = this.describeHeld();
        this.subject = "the user data of this page";
        this.loss = "so it keeps none";
        this.mount = null;
        this.unlock = null;
        this.refusal = "";
        this.groups = new Map((appGroups ?? []).map((group) => [group, HaylenUserData.describeGroup(group)]));
    }

    describeHeld() {
        const holder = this.storageNamespace === undefined ? "Another tab of this site uses its user data" : "Another tab of this site uses the storage namespace \"" + this.storageNamespace + "\"";
        return holder + ", so this page keeps no user data. Close the other tab and load this page again.";
    }

    static describeGroup(group) {
        const root = "/groups/" + group;
        const held = "Another tab of this site uses the app group \"" + group + "\", so this page shares no files through it. Close the other tab and load this page again.";
        return { root, lock: "haylen-user-data:" + root, held, subject: "the app group \"" + group + "\"", loss: "so this page shares no files through it", mount: null, unlock: null, refusal: "" };
    }

    // Takes the lock of a database, or keeps the sentence of why the page cannot, in its `refusal`.
    static take(database) {
        if (!navigator.locks) {
            return Promise.resolve();
        }

        return new Promise((resolve) => {
            const granted = (lock) => {
                if (lock === null) {
                    database.refusal = database.held;
                    resolve();
                    return undefined;
                }

                resolve();
                return new Promise((release) => (database.unlock = release));
            };
            navigator.locks.request(database.lock, { ifAvailable: true }, granted).catch((error) => {
                database.refusal = "The browser refused the lock of " + database.subject + ", " + database.loss + ": " + error.message;
                resolve();
            });
        });
    }

    // Copies the files of a database into its folder, or those of the folder into the database. What a try that failed had copied stays, and the next one copies the rest.
    static async sync(database, populate) {
        for (let tries = 1; ; ++tries) {
            try {
                return await new Promise((resolve, reject) => IDBFS.syncfs(database.mount, populate, (error) => (error ? reject(error) : resolve())));
            } catch (error) {
                HaylenUserData.disconnect(database);
                if (tries === HaylenUserData.kTries) {
                    throw error;
                }
            }
        }
    }

    // The file system of Emscripten keeps the connection of each database under its folder and never opens another one by itself.
    static disconnect(database) {
        const connection = IDBFS.dbs[database.root];
        delete IDBFS.dbs[database.root];
        connection?.close();
    }

    // A save writes a folder over its database and removes from it every file that the folder lacks, so a database that did not load leaves its folder, and the storage refuses the writes of the app instead of writing over data that it never saw.
    static async loadDatabase(database) {
        await HaylenUserData.take(database);
        if (database.refusal !== "") {
            console.warn(database.refusal);
            return;
        }

        database.mount = FS.mount(IDBFS, {}, database.root).mount;
        try {
            await HaylenUserData.sync(database, true);
        } catch (error) {
            database.refusal = "The browser could not load " + database.subject + ", " + database.loss + ": " + (error.message || error);
            console.error(database.refusal);
            FS.unmount(database.root);
            database.mount = null;
        }
    }

    // Takes the locks of the user data and of the app groups, then mounts and loads the databases whose locks this tab holds before the app starts.
    load() {
        if (!navigator.locks) {
            console.warn("This browser offers no Web Locks API, which browsers give only to secure pages, so the page cannot tell whether another tab of the site writes the same user data.");
        }

        const databases = this.databases();
        for (const database of databases) {
            FS.mkdirTree(database.root);
        }
        this.runtime.holdStart("haylen-user-data", "the user data");
        Promise.all(databases.map((database) => HaylenUserData.loadDatabase(database))).then(() => this.runtime.releaseStart("haylen-user-data", "the user data"));
    }

    databases() {
        return [this, ...this.groups.values()];
    }

    // Answers why the page keeps an app group from the app, or an empty text for a group whose database it loaded.
    groupRefusal(group) {
        const database = this.groups.get(group);
        if (database === undefined) {
            return "The page loaded no database of the app group \"" + group + "\". List the group in \"storage.appGroups\" of \"haylen.json\", whose databases the page loads before the app starts.";
        }

        return database.refusal;
    }

    // The engine asks after each of its writes and never waits, so a failure goes to the console.
    persist() {
        this.save().catch((error) => console.error(error.message));
    }

    // Saves the files as they are once the calls of the engine that run now returned, one save at a time, since a save reads the files while the database answers it. Everything that asks before a save starts shares it, such as the writes of one frame.
    save() {
        if (this.nextSave === null) {
            this.nextSave = this.lastSave.then(() => {
                this.nextSave = null;
                const save = this.write();
                // Whoever asked for this save hears its failure, and the next one only waits for its end.
                this.lastSave = save.catch(() => undefined);
                return save;
            });
        }

        return this.nextSave;
    }

    // Saves every database that loaded and fails once all of them ended, with each one that the browser did not save.
    async write() {
        const databases = this.databases().filter((database) => database.mount !== null);
        const saves = await Promise.allSettled(databases.map((database) => HaylenUserData.sync(database, false)));
        const failures = saves.flatMap((save, index) => (save.status === "rejected" ? ["The browser did not save " + databases[index].subject + ", so the next visit finds it as it was before: " + (save.reason.message || save.reason)] : []));
        if (failures.length > 0) {
            throw HaylenEngineCalls.failure("failed", failures.join("\n"));
        }
    }

    // The runtime that ends lets the next one, in this tab or another, take the user data.
    release() {
        for (const database of this.databases()) {
            if (database.unlock !== null) {
                database.unlock();
                database.unlock = null;
            }
        }
    }
}

// The mixer of the audio outputs that `AudioOutput.cpp` drives, one per audio device of the engine, which mixes blocks of interleaved samples and posts them to the processor of the output through the port that the page hands it. The processor answers with the frames it played and the buffers of the blocks it copied, and the mixer mixes new blocks until the audio queued ahead of the output is back at its target, so neither shared memory nor threads are needed. The page side owns the audio context and the node of each output. A context or a processor that the browser refuses reaches the engine through `haylen_web_audio_failed`, which leaves the app without sound with the reason in its log, on the page and in the Worker mode alike.
// The thread that mixes also plays the frames, so a long frame keeps it from mixing. The queue then grows until it outlasts the longest frame of the last seconds, and shrinks back to the frames that the engine asks for once the frames are short again, since a longer queue makes every sound later. A pause beyond `kLongestMilliseconds`, such as a scene that loads, is no frame that a queue covers, so it leaves the queue as it is.
class HaylenMixer {
    static kLongestMilliseconds = 200;
    // What the queue holds beyond the longest frame, for the time that the blocks travel to the processor.
    static kMarginMilliseconds = 20;
    // The longest frame of the current span and of the one before it count, so a frame counts for one to two spans.
    static kSpanMilliseconds = 10000;

    constructor(runtime) {
        this.runtime = runtime;
        this.outputs = new Map();
    }

    isSupported() {
        return this.runtime.page.audio.isSupported();
    }

    getRouteChannels() {
        return this.runtime.page.audio.getRoute().channels;
    }

    getRouteChanges() {
        return this.runtime.page.audio.getRoute().changes;
    }

    open(device, channels, sampleRate, blockFrames, bufferedFrames) {
        const scratch = HaylenEngineCalls.allocate(blockFrames * channels * Float32Array.BYTES_PER_ELEMENT);
        const capacity = Math.max(bufferedFrames, Math.ceil((sampleRate * HaylenMixer.kLongestMilliseconds) / 1000));
        this.outputs.set(device, { device, channels, sampleRate, blockFrames, bufferedFrames, capacity, targetFrames: bufferedFrames, filledAt: null, span: { start: 0, longest: 0, before: 0 }, port: null, started: false, queued: 0, blocks: 0, underruns: 0, spare: [], scratch });
        this.runtime.page.audio.open(device, channels, sampleRate, blockFrames, capacity);
    }

    // Takes the time since the mixer last filled the queue, which a long frame stretches, into the length of the queue.
    static follow(output) {
        const now = performance.now();
        const pause = output.filledAt === null ? 0 : now - output.filledAt;
        output.filledAt = now;

        const span = output.span;
        if (now - span.start > HaylenMixer.kSpanMilliseconds) {
            span.before = span.longest;
            span.longest = 0;
            span.start = now;
        }

        if (pause <= HaylenMixer.kLongestMilliseconds) {
            span.longest = Math.max(span.longest, pause);
        }

        const needed = ((Math.max(span.longest, span.before) + HaylenMixer.kMarginMilliseconds) * output.sampleRate) / 1000;
        output.targetFrames = Math.min(output.capacity, Math.max(output.bufferedFrames, Math.ceil(needed)));
    }

    static mixBlock(output) {
        const samples = output.spare.pop() || new Float32Array(output.blockFrames * output.channels);
        Module._haylen_web_audio_render(output.device, output.scratch, output.blockFrames);
        const first = output.scratch / Float32Array.BYTES_PER_ELEMENT;
        samples.set(Module.HEAPF32.subarray(first, first + samples.length));
        output.port.postMessage(samples, [samples.buffer]);
        output.queued += output.blockFrames;
        output.blocks += 1;
    }

    static fill(output) {
        HaylenMixer.follow(output);
        while (output.started && output.port !== null && output.queued + output.blockFrames <= output.targetFrames) {
            HaylenMixer.mixBlock(output);
        }
    }

    // Takes the port of the processor once the page connected it, unless the output closed meanwhile.
    connect(device, port) {
        const output = this.outputs.get(device);
        if (output === undefined) {
            port.close();
            return;
        }

        output.port = port;
        port.onmessage = (event) => HaylenMixer.played(output, event.data);

        if (output.started) {
            port.postMessage({ active: true });
            HaylenMixer.fill(output);
        }
    }

    // The page refuses an output after it opened, so in the Worker mode the output may have closed meanwhile, and the engine no longer knows it.
    fail(device, reason) {
        if (this.outputs.has(device)) {
            HaylenEngineCalls.call("haylen_web_audio_failed", null, ["number", "string"], [device, reason]);
        }
    }

    static played(output, report) {
        output.queued -= report.played;
        output.underruns = report.underruns;
        for (const buffer of report.buffers) {
            output.spare.push(new Float32Array(buffer));
        }

        HaylenMixer.fill(output);
    }

    // The engine starts and stops the output from inside a frame, so the first blocks are mixed once the frame returned.
    start(device) {
        const output = this.outputs.get(device);
        output.started = true;
        if (output.port !== null) {
            output.port.postMessage({ active: true });
        }

        this.runtime.page.audio.start(device);
        queueMicrotask(() => HaylenMixer.fill(output));
    }

    // The processor keeps what it has queued and plays silence, so the output goes on where it stopped.
    stop(device) {
        const output = this.outputs.get(device);
        output.started = false;
        output.filledAt = null;
        if (output.port !== null) {
            output.port.postMessage({ active: false });
        }

        this.runtime.page.audio.stop(device);
    }

    // The processor of a closed output ends, so the browser releases its node.
    close(device) {
        const output = this.outputs.get(device);
        this.outputs.delete(device);
        if (output.port !== null) {
            output.port.onmessage = null;
            output.port.postMessage({ ended: true });
            output.port.close();
        }

        Module._free(output.scratch);
        this.runtime.page.audio.close(device);
    }

    isLocked(device) {
        return this.runtime.page.audio.isLocked(device);
    }

    // What the mixer tells about the first output for `onStats`.
    stats() {
        const [output] = this.outputs.values();
        if (!output) {
            return {};
        }

        return { bufferedMilliseconds: (output.queued * 1000) / output.sampleRate, blocks: output.blocks, underruns: output.underruns };
    }
}

// The videos of the engine that `VideoDecoder.cpp` reads, which play in elements of the page side. On the page the engine reads their pictures and sound from the elements, and in the Worker mode from what the page posts: the newest picture of each video as an `ImageBitmap`, which the worker draws into a canvas of the size the engine asks for, what the element knows and its sound.
class HaylenVideoDecoder {
    constructor(runtime) {
        this.runtime = runtime;
        this.nextId = 1;
        this.parts = new Map();
        this.posted = new Map();
    }

    static describeUnknown() {
        return { width: 0, height: 0, duration: 0, sampleRate: 0, error: "", ended: false, time: 0 };
    }

    // The answer is 0 while no new picture shows, 1 for a picture, 2 at the end and 3 for an error.
    readPostedFrame(id, pixels, width, height) {
        const video = this.posted.get(id);
        if (video.state.error) {
            return 3;
        }

        if (video.bitmap === null) {
            return video.state.ended ? 2 : 0;
        }

        if (width <= 0 || height <= 0) {
            return 0;
        }

        if (!video.canvas || video.canvas.width !== width || video.canvas.height !== height) {
            video.canvas = new OffscreenCanvas(width, height);
            video.context = video.canvas.getContext("2d", { willReadFrequently: true });
        }

        video.context.drawImage(video.bitmap, 0, 0, width, height);
        pixels.set(video.context.getImageData(0, 0, width, height).data);
        video.bitmap.close();
        video.bitmap = null;
        return 1;
    }

    begin() {
        const id = this.nextId++;
        this.parts.set(id, []);
        return id;
    }

    append(id, pointer, length) {
        this.parts.get(id).push(Module.HEAPU8.slice(pointer, pointer + length));
    }

    open(id, type) {
        const parts = this.parts.get(id);
        this.parts.delete(id);

        if (this.runtime.hostedInWorker) {
            this.posted.set(id, { state: HaylenVideoDecoder.describeUnknown(), bitmap: null, canvas: null, context: null, samples: [], seeks: 0 });
        }

        this.runtime.page.video.open(id, type, parts);
    }

    info(id) {
        return JSON.stringify(this.runtime.hostedInWorker ? this.posted.get(id).state : this.runtime.page.video.info(id));
    }

    play(id, rate) {
        this.runtime.page.video.play(id, rate);
    }

    pause(id) {
        this.runtime.page.video.pause(id);
    }

    frame(id, pointer, width, height) {
        const pixels = Module.HEAPU8.subarray(pointer, pointer + width * height * 4);
        return this.runtime.hostedInWorker ? this.readPostedFrame(id, pixels, width, height) : this.runtime.page.video.frame(id, pixels, width, height);
    }

    takeSound(id, pointer, capacity) {
        const first = pointer / Float32Array.BYTES_PER_ELEMENT;
        const samples = Module.HEAPF32.subarray(first, first + capacity);
        return this.runtime.hostedInWorker ? HaylenVideoDecoder.takeSamples(this.posted.get(id).samples, samples) : this.runtime.page.video.takeSound(id, samples);
    }

    // Copies the oldest blocks of samples into `samples`, as many as fit, and returns how many it copied, keeping the rest of a block that did not fit. The page side shares it for the videos it plays itself.
    static takeSamples(blocks, samples) {
        let copied = 0;
        while (blocks.length > 0 && copied < samples.length) {
            const block = blocks[0];
            const count = Math.min(block.length, samples.length - copied);
            samples.set(block.subarray(0, count), copied);
            copied += count;

            if (count === block.length) {
                blocks.shift();
            } else {
                blocks[0] = block.subarray(count);
            }
        }

        return copied;
    }

    seek(id, seconds) {
        if (this.runtime.hostedInWorker) {
            const video = this.posted.get(id);
            video.samples = [];
            video.state = { ...video.state, ended: false, time: seconds };
            ++video.seeks;
            if (video.bitmap !== null) {
                video.bitmap.close();
                video.bitmap = null;
            }
        }

        this.runtime.page.video.seek(id, seconds);
    }

    time(id) {
        return this.runtime.hostedInWorker ? this.posted.get(id).state.time : this.runtime.page.video.time(id);
    }

    close(id) {
        const video = this.posted.get(id);
        if (video !== undefined && video.bitmap !== null) {
            video.bitmap.close();
        }

        this.posted.delete(id);
        this.runtime.page.video.close(id);
    }

    // What the page posted of a video in the Worker mode: its newest picture, what its element knows or its sound. What it posted before it heard of the last seek belongs to the time that the video left.
    receive(message) {
        const video = this.posted.get(message.id);
        if (video === undefined || message.seeks !== video.seeks) {
            if (message.bitmap) {
                message.bitmap.close();
            }

            return;
        }

        if (message.type === "videoState") {
            video.state = message.state;
        } else if (message.type === "videoSound") {
            video.samples.push(message.samples);
        } else {
            if (video.bitmap !== null) {
                video.bitmap.close();
            }

            video.bitmap = message.bitmap;
        }
    }
}

// The video frames that the engine samples, each by an id that the graphics device of WebGL2 reads and that the engine closes once the device copied the frame into its texture, or once a newer frame replaced it.
class HaylenVideoFrames {
    static kLastId = 0x7fffffff;

    constructor() {
        this.frames = new Map();
        this.lastId = 0;
    }

    keep(frame) {
        this.lastId = this.lastId === HaylenVideoFrames.kLastId ? 1 : this.lastId + 1;
        this.frames.set(this.lastId, frame);
        return this.lastId;
    }

    get(id) {
        return this.frames.get(id);
    }

    close(id) {
        this.frames.get(id).close();
        this.frames.delete(id);
    }
}

// The streams of the web parts of plugins by the key of the page side, each with its handle in the engine and a block of wasm memory for its pushes.
class HaylenStreams {
    constructor(runtime) {
        this.runtime = runtime;
        this.open = new Map();
    }

    // Keeps a block of wasm memory of at least `size` bytes for the pushes of a stream. A new block may grow the memory, which detaches the views taken before, so callers read `Module.HEAPU8` or `Module.HEAPF32` only after it.
    static reserveMemory(stream, size) {
        if (stream.size < size) {
            const memory = HaylenEngineCalls.allocate(size);
            Module._free(stream.memory);
            stream.memory = memory;
            stream.size = size;
        }

        return stream.memory;
    }

    static roomOf(stream) {
        return stream.kind === "audio" ? Module._haylen_web_audio_stream_room(stream.handle) : 0;
    }

    // The room of an audio stream and all the frames that it was handed, those that did not fit included.
    audioState(key) {
        const stream = this.open.get(key);
        return { room: HaylenStreams.roomOf(stream), received: stream.received };
    }

    has(key) {
        return this.open.has(key);
    }

    connect(key, kind, args) {
        const handle = kind === "video" ? HaylenEngineCalls.callWithStrings("haylen_web_open_video_stream", "number", ["string", "string"], args) : HaylenEngineCalls.callWithStrings("haylen_web_open_audio_stream", "number", ["string", "string", "number", "number", "number"], args);
        if (!handle) {
            console.error(JSON.parse(Module.UTF8ToString(Module._haylen_web_stream_error())).message);
            this.runtime.page.streamOpened(key, false, 0);
            return;
        }

        const stream = { handle, kind, memory: 0, size: 0, received: 0, canvas: null, context: null };
        this.open.set(key, stream);
        this.runtime.page.streamOpened(key, true, HaylenStreams.roomOf(stream));
    }

    // Hands a source of a video stream, an element, a canvas, an image or a `VideoFrame`, to the engine as a `VideoFrame` where the graphics API of the engine samples them, and otherwise draws it into a canvas of its size and hands its RGBA pixels to the engine.
    pushVideo(key, source, width, height, time) {
        const stream = this.open.get(key);
        if (Module._haylen_web_video_stream_takes_frames(stream.handle) === 1) {
            return this.pushFrame(stream, source, width, height, time);
        }

        if (!stream.canvas || stream.canvas.width !== width || stream.canvas.height !== height) {
            stream.canvas = new OffscreenCanvas(width, height);
            stream.context = stream.canvas.getContext("2d", { willReadFrequently: true });
        }

        stream.context.clearRect(0, 0, width, height);
        stream.context.drawImage(source, 0, 0, width, height);
        const pixels = stream.context.getImageData(0, 0, width, height).data;
        const memory = HaylenStreams.reserveMemory(stream, pixels.length);
        Module.HEAPU8.set(pixels, memory);
        return HaylenEngineCalls.checked(Module._haylen_web_push_video_frame(stream.handle, memory, width, height, time), Module._haylen_web_stream_error) === 1;
    }

    // The engine keeps a frame of its own, a clone of a `VideoFrame`, which shares its pixels, or a frame of any other source, so the source stays with the plugin.
    pushFrame(stream, source, width, height, time) {
        const frame = source instanceof VideoFrame ? source.clone() : new VideoFrame(source, { timestamp: Math.round(time * 1e6) });
        const id = this.runtime.videoFrames.keep(frame);
        return HaylenEngineCalls.checked(Module._haylen_web_push_gpu_video_frame(stream.handle, id, width, height, time), Module._haylen_web_stream_error) === 1;
    }

    pushAudio(key, samples, channels) {
        const stream = this.open.get(key);
        const memory = HaylenStreams.reserveMemory(stream, samples.length * Float32Array.BYTES_PER_ELEMENT);
        Module.HEAPF32.set(samples, memory / Float32Array.BYTES_PER_ELEMENT);
        stream.received += samples.length / channels;
        return HaylenEngineCalls.checked(Module._haylen_web_push_audio_frames(stream.handle, memory, samples.length / channels), Module._haylen_web_stream_error);
    }

    audioKeys() {
        return [...this.open].filter(([, stream]) => stream.kind === "audio").map(([key]) => key);
    }
}

// The page side of the Worker mode as the engine side sees it: every call of the engine into the page goes to the page as a message, in the order of the calls, and what the engine reads during a frame comes from the state that the page posted last. It offers the same functions as the `HaylenPage` of the page.
class HaylenPageLink {
    static kHeartbeatMilliseconds = 250;
    static kStreamRoomMilliseconds = 50;

    constructor(runtime, state) {
        this.runtime = runtime;
        this.state = state;
        this.outputCanvases = new Map();
        // The graphics API that the canvas of the worker holds a context of, and the one that it asked the page for a new canvas for.
        this.canvasApi = null;
        this.askedApi = null;
        this.roomTimer = null;
        this.audio = new HaylenPageAudioLink(this);
        this.audioSession = new HaylenAudioSessionLink(this);
        this.video = new HaylenPageVideoLink(this);
        this.accessibility = new HaylenAccessibilityLink(this);
        this.textFields = new HaylenTextFieldsLink(this);
        this.device = new HaylenDeviceLink(this);
        this.peerConnections = new HaylenPeerConnectionsLink(this);
        this.nativeViews = new HaylenNativeViewsLink(this);
    }

    // The buffers of the values of a call, which move to the page, while the memory of the module stays.
    static transfers(values, found = []) {
        for (const value of values) {
            if (ArrayBuffer.isView(value) && value.buffer !== Module.HEAPU8.buffer) {
                found.push(value.buffer);
            } else if (Array.isArray(value)) {
                HaylenPageLink.transfers(value, found);
            }
        }

        return found;
    }

    post(message, transfer) {
        self.postMessage(message, transfer || []);
    }

    callPage(path, values) {
        this.post({ type: "page", path, values }, HaylenPageLink.transfers(values));
    }

    reportLog(level, message) {
        this.callPage("reportLog", [level, message]);
    }

    reportError(error) {
        this.callPage("reportError", [error]);
    }

    reportFailure(code, phase, message) {
        this.callPage("reportFailure", [code, phase, message]);
    }

    contentStoreAddress() {
        return this.state.contentStore;
    }

    // The address of a file next to the runtime script, which the worker loaded from there too.
    runtimeFile(name) {
        return locateFile(HaylenPage.addressOf(this.runtime.options, name));
    }

    // Asks the page for a new canvas once for a graphics API that the canvas of the worker gives no context of, and returns whether the worker holds a canvas for it.
    readyCanvas(api) {
        if (this.canvasApi === null) {
            this.canvasApi = api;
        }

        if (this.canvasApi !== api && this.askedApi !== api) {
            this.askedApi = api;
            this.callPage("worker.renewCanvas", []);
        }

        return this.canvasApi === api;
    }

    // The canvas stays an element of the page, whose selector the worker hands the engine parts of plugins.
    canvasSelector() {
        return this.state.canvasSelector;
    }

    // The bridge of the page ends this worker too, whose runtime never starts.
    refuseStart(message) {
        this.callPage("worker.refuseStart", [message]);
    }

    reportStarted(app) {
        this.callPage("reportStarted", [app]);
    }

    reportStopped(status) {
        this.callPage("reportStopped", [status]);
    }

    reportSplashEnded(fadeOut) {
        this.callPage("reportSplashEnded", [fadeOut]);
    }

    followsLoadProgress() {
        return this.state.followsLoadProgress;
    }

    reportReloaded(report) {
        this.callPage("reportReloaded", [report]);
    }

    reportLoadProgress(progress) {
        this.callPage("reportLoadProgress", [progress]);
    }

    reportLogPoint(hit) {
        this.callPage("reportLogPoint", [hit]);
    }

    // The statistics carry the numbers of the mixer, which the page merges with what its audio context tells.
    reportStats(stats) {
        this.callPage("reportStats", [{ ...stats, mixer: this.runtime.mixer.stats() }]);
    }

    setDrawableWidth(width) {
        this.callPage("setDrawableWidth", [width]);
    }

    dispatch(call, method, params, buffers) {
        this.callPage("dispatch", [call, method, params, buffers]);
    }

    cancel(call) {
        this.callPage("cancel", [call]);
    }

    deliver(event, payload) {
        this.callPage("deliver", [event, payload]);
    }

    openScreen(id, plugin, name, params, buffers, state) {
        this.callPage("openScreen", [id, plugin, name, params, buffers, state]);
    }

    cancelScreen(id) {
        this.callPage("cancelScreen", [id]);
    }

    setFullscreen(id, value, display) {
        this.callPage("setFullscreen", [id, value, display]);
    }

    keepScreenOn(id, value) {
        this.callPage("keepScreenOn", [id, value]);
    }

    lockPointer(id, value, raw) {
        this.callPage("lockPointer", [id, value, raw]);
    }

    writeClipboard(id, text) {
        this.callPage("writeClipboard", [id, text]);
    }

    readClipboard(id) {
        this.callPage("readClipboard", [id]);
    }

    readNotice(id, file) {
        this.callPage("readNotice", [id, file]);
    }

    requestEveryScreen(id) {
        this.callPage("requestEveryScreen", [id]);
    }

    lockOrientation(id, value) {
        this.callPage("lockOrientation", [id, value]);
    }

    openOutput(number, display, title, fullscreen, width, height) {
        this.callPage("openOutput", [number, display, title, fullscreen, width, height]);
    }

    // The canvas of an output leaves with the output.
    closeOutput(number) {
        this.outputCanvases.delete(number);
        this.callPage("closeOutput", [number]);
    }

    updateOutputAccessibility(number, records) {
        this.callPage("updateOutputAccessibility", [number, records]);
    }

    setTitle(title) {
        this.callPage("setTitle", [title]);
    }

    setCursor(cursor) {
        this.callPage("setCursor", [cursor]);
    }

    rumbleGamepad(index, low, high, seconds) {
        this.callPage("rumbleGamepad", [index, low, high, seconds]);
    }

    streamOpened(key, opened, room) {
        this.callPage("streamOpened", [key, opened, room]);
    }

    reportRoom(key) {
        const { room, received } = this.runtime.streams.audioState(key);
        this.callPage("streamRoom", [key, room, received]);
    }

    canvasPixels() {
        return this.state.canvasPixels;
    }

    safeAreaInsets() {
        return this.state.safeArea;
    }

    fold() {
        return this.state.fold;
    }

    orientation() {
        return this.state.orientation;
    }

    isFullscreen() {
        return this.state.fullscreen;
    }

    clipboardText() {
        return this.state.clipboard;
    }

    displays() {
        return this.state.displays;
    }

    languages() {
        return this.state.languages;
    }

    systemInfo() {
        return this.state.systemInfo;
    }

    isHandheld() {
        return this.state.handheld;
    }

    nativePlugins() {
        return this.state.nativePlugins;
    }

    gamepads() {
        return this.state.gamepads;
    }

    outputCanvas(number) {
        return this.outputCanvases.get(number) ?? null;
    }

    // Reports the room of every audio stream while one is open, so the page knows how many frames fit.
    reportRooms() {
        for (const key of this.runtime.streams.audioKeys()) {
            this.reportRoom(key);
        }
    }

    receiveStream(message) {
        const streams = this.runtime.streams;
        if (message.operation === "open") {
            streams.connect(message.key, message.kind, message.args);
            if (message.kind === "audio" && this.roomTimer === null) {
                this.roomTimer = setInterval(() => this.reportRooms(), HaylenPageLink.kStreamRoomMilliseconds);
            }

            return;
        }

        // The worker owns the video frames that the page transfers, and closes each once the engine has its pixels, or once a stream that closed drops it.
        if (message.operation === "video") {
            try {
                if (streams.has(message.key)) {
                    streams.pushVideo(message.key, message.frame, message.width, message.height, message.time);
                }
            } finally {
                message.frame.close();
            }

            return;
        }

        if (!streams.has(message.key)) {
            return;
        }

        streams.pushAudio(message.key, message.samples, message.channels);
        this.reportRoom(message.key);
    }

    // Answers a request of the page with the result of its work, or with the code and the sentence of its failure.
    answer(id, work) {
        work.then(
            (result) => this.post({ type: "answer", id, ok: true, result }),
            (error) => this.post({ type: "answer", id, ok: false, error: { code: error.code || "failed", message: String(error.message || error) } }),
        );
    }

    // The page posts the calls of its page side into the engine, its input, the state that the engine reads during a frame, the requests of the editor, the engine parts of its plugins, the ports and the failures of the audio outputs, the pushes of streams, the pictures, state and sound of videos, the canvases of outputs and the canvas that takes the place of the one before.
    receive(message) {
        const runtime = this.runtime;
        switch (message.type) {
        case "engine":
            runtime.whenReady(() => HaylenEngineCalls.call(message.name, null, message.types, message.values));
            return;
        case "state":
            Object.assign(this.state, message.values);
            return;
        case "request":
            this.answer(message.id, runtime.editor.request(message.method, message.params));
            return;
        case "pluginLibraries":
            this.answer(message.id, runtime.loadPluginLibraries(message.plugins));
            return;
        case "audioPort":
            runtime.mixer.connect(message.device, message.port);
            return;
        case "audioFailed":
            runtime.mixer.fail(message.device, message.reason);
            return;
        case "stream":
            runtime.whenReady(() => this.receiveStream(message));
            return;
        case "videoFrame":
        case "videoState":
        case "videoSound":
            runtime.videoDecoder.receive(message);
            return;
        case "output":
            this.outputCanvases.set(message.number, message.canvas);
            return;
        case "canvas":
            Module.canvas = message.canvas;
            this.canvasApi = this.askedApi;
            return;
        default:
            throw new Error("The page and the worker of the runtime come from different builds of Haylen, since the worker does not know the message \"" + message.type + "\" of the page. Upload every file of the runtime from one build and load the page again.");
        }
    }

    // The engine side posts `ready` once the runtime runs and a heartbeat while the worker answers.
    listen() {
        self.onmessage = (event) => this.receive(event.data);
        Module.postRun.push(() => this.post({ type: "ready" }));
        setInterval(() => this.post({ type: "heartbeat" }), HaylenPageLink.kHeartbeatMilliseconds);
    }
}

// The audio contexts of the page in the Worker mode, which own the node of each output, and whether the browser lets them play, from the state of the page.
class HaylenPageAudioLink {
    constructor(link) {
        this.link = link;
    }

    open(device, channels, sampleRate, blockFrames, capacity) {
        this.link.callPage("audio.open", [device, channels, sampleRate, blockFrames, capacity]);
    }

    start(device) {
        this.link.callPage("audio.start", [device]);
    }

    stop(device) {
        this.link.callPage("audio.stop", [device]);
    }

    close(device) {
        this.link.callPage("audio.close", [device]);
    }

    endInterruption(id) {
        this.link.callPage("audio.endInterruption", [id]);
    }

    isSupported() {
        return this.link.state.audioSupported;
    }

    isLocked(device) {
        return this.link.state.audioLocks.includes(device);
    }

    getRoute() {
        return this.link.state.audioRoute;
    }
}

// The audio session of the page in the Worker mode, whose support and interruptions the worker reads from the state of the page.
class HaylenAudioSessionLink {
    constructor(link) {
        this.link = link;
    }

    apply(type) {
        this.link.callPage("audioSession.apply", [type]);
    }

    isSupported() {
        return this.link.state.audioSession.supported;
    }

    isInterrupted() {
        return this.link.state.audioSession.interrupted;
    }
}

// The video elements of the page in the Worker mode, whose pictures, state and sound the page posts to the decoder.
class HaylenPageVideoLink {
    constructor(link) {
        this.link = link;
    }

    open(id, type, parts) {
        this.link.callPage("video.open", [id, type, parts]);
    }

    play(id, rate) {
        this.link.callPage("video.play", [id, rate]);
    }

    pause(id) {
        this.link.callPage("video.pause", [id]);
    }

    seek(id, seconds) {
        this.link.callPage("video.seek", [id, seconds]);
    }

    close(id) {
        this.link.callPage("video.close", [id]);
    }
}

// The mirror of the UI for screen readers on the page in the Worker mode.
class HaylenAccessibilityLink {
    constructor(link) {
        this.link = link;
    }

    update(changes) {
        this.link.callPage("accessibility.update", [changes]);
    }

    announce(text, interrupt) {
        this.link.callPage("accessibility.announce", [text, interrupt]);
    }
}

// The reports of the system that the page follows for the observers of the engine in the Worker mode. The engine starts to observe them before the runtime of the worker runs, so the page follows them from then on and the reports that it posts back wait in the worker until the runtime runs.
class HaylenDeviceLink {
    constructor(link) {
        this.link = link;
    }

    follow(report) {
        this.link.callPage("device.follow", [report]);
    }

    stop(report) {
        this.link.callPage("device.stop", [report]);
    }
}

// The WebRTC connections of the page in the Worker mode, since browsers run WebRTC only on the page.
class HaylenPeerConnectionsLink {
    constructor(link) {
        this.link = link;
    }

    open(id, configuration) {
        this.link.callPage("peerConnections.open", [id, configuration]);
    }

    offer(id) {
        this.link.callPage("peerConnections.offer", [id]);
    }

    signal(id, text) {
        this.link.callPage("peerConnections.signal", [id, text]);
    }

    send(id, channel, bytes) {
        this.link.callPage("peerConnections.send", [id, channel, bytes]);
    }

    release(id) {
        this.link.callPage("peerConnections.release", [id]);
    }
}

// The native views of the page in the Worker mode. The places of the views and of the overlays of a frame wait for the end of the frame and go to the page in one message, with the picture that the WebGPU device drew into the canvas of each overlay that the frame placed, so the views and the content of the GUI over them move together.
class HaylenNativeViewsLink {
    constructor(link) {
        this.link = link;
        this.canvases = new Map();
        this.views = new Map();
        this.overlays = new Map();
    }

    create(id, plugin, name, params, mode, interaction, focusable, cutouts, output) {
        this.link.callPage("nativeViews.create", [id, plugin, name, params, mode, interaction, focusable, cutouts, output]);
    }

    update(id, values, regions) {
        this.views.set(id, [id, values, regions]);
    }

    setParams(id, params) {
        this.link.callPage("nativeViews.setParams", [id, params]);
    }

    pointer(id, phase, device, pointerId, x, y, button, scrollX, scrollY, precise, modifiers) {
        this.link.callPage("nativeViews.pointer", [id, phase, device, pointerId, x, y, button, scrollX, scrollY, precise, modifiers]);
    }

    key(id, key, down, repeat, modifiers) {
        this.link.callPage("nativeViews.key", [id, key, down, repeat, modifiers]);
    }

    text(id, text) {
        this.link.callPage("nativeViews.text", [id, text]);
    }

    focus(id, last) {
        this.link.callPage("nativeViews.focus", [id, last]);
    }

    blur(id) {
        this.link.callPage("nativeViews.blur", [id]);
    }

    release(id) {
        this.views.delete(id);
        this.link.callPage("nativeViews.release", [id]);
    }

    // The WebGPU device draws the overlay into a canvas of the worker, whose size it sets.
    openOverlay(id, output) {
        const canvas = new OffscreenCanvas(1, 1);
        this.canvases.set(id, canvas);
        this.link.callPage("nativeViews.openOverlay", [id, output]);
        return canvas;
    }

    updateOverlay(id, x, y, width, height, layer, visible) {
        this.overlays.set(id, [id, x, y, width, height, layer, visible]);
    }

    releaseOverlay(id) {
        this.canvases.delete(id);
        this.overlays.delete(id);
        this.link.callPage("nativeViews.releaseOverlay", [id]);
    }

    flush() {
        if (this.views.size === 0 && this.overlays.size === 0) {
            return;
        }

        const pictures = [];
        const overlays = [...this.overlays.values()].map((values) => {
            const picture = values[6] ? this.canvases.get(values[0]).transferToImageBitmap() : null;
            if (picture !== null) {
                pictures.push(picture);
            }

            return [...values, picture];
        });
        const views = [...this.views.values()];
        this.views.clear();
        this.overlays.clear();
        this.link.post({ type: "page", path: "nativeViews.apply", values: [views, overlays] }, [...pictures, ...views.flatMap(([, values, regions]) => [values.buffer, regions.buffer])]);
    }
}

// The hidden text fields of the page in the Worker mode.
class HaylenTextFieldsLink {
    constructor(link) {
        this.link = link;
    }

    edit(field) {
        this.link.callPage("textFields.edit", [field]);
    }

    finish() {
        this.link.callPage("textFields.finish", []);
    }

    setFields(fields, tapSlop) {
        this.link.callPage("textFields.setFields", [fields, tapSlop]);
    }

    submitForm(form) {
        this.link.callPage("textFields.submitForm", [form]);
    }
}

// The WebGL2 context of the canvas of the app through a loss, on the page and on the `OffscreenCanvas` of the Worker mode alike. A browser restores a lost context only when the page prevents the default of the event `webglcontextlost`, after which it clears the loss of the context and fires `webglcontextrestored`, and the engine makes its GPU device again on the restored context. The runtime counts the losses of each canvas, so the engine also sees a loss that the browser restored before a frame of the app ran, as in a page whose frames stopped in the background.
class HaylenContextLoss {
    constructor() {
        this.losses = new WeakMap();
        this.contexts = new Set();
        // One listener for every canvas, so a canvas whose context the engine makes again holds it once.
        this.keep = (event) => {
            event.preventDefault();
            this.losses.set(event.target, this.count(event.target) + 1);
        };
    }

    watch(context) {
        this.contexts.add(context);
        context.canvas.addEventListener("webglcontextlost", this.keep);
    }

    // Hands the contexts back to the browser once the runtime ended, as its device of WebGPU goes. A page keeps only a few contexts, 16 in Chrome, which takes the oldest one away for the next, and a context without a device otherwise lives as long as its canvas. A context that the browser already took away has no extensions.
    release() {
        for (const context of this.contexts) {
            context.canvas.removeEventListener("webglcontextlost", this.keep);
            context.getExtension("WEBGL_lose_context")?.loseContext();
        }

        this.contexts.clear();
    }

    count(canvas) {
        return this.losses.get(canvas) ?? 0;
    }
}

// The formatter of numbers, dates and lists of the engine on the web, which writes them through the `Intl` of the browser in the Gregorian calendar. Each request and its answer cross as JSON, and an answer holds the text, the facts of a calendar or the code and the message of a failure.
class HaylenFormatter {
    // The engine names the language of the call and the one that takes its place in a browser that does not know it, since `Intl` alone would turn to the language of the browser.
    // A failure answers the code `failed` with a sentence that names the language whose text the browser could not write.
    answer(request) {
        const call = JSON.parse(request);
        try {
            call.language = Intl.DateTimeFormat.supportedLocalesOf([call.language, call.fallback])[0];
            switch (call.kind) {
                case "number":
                    return JSON.stringify({ text: this.formatNumber(call) });
                case "date":
                    return JSON.stringify({ text: this.formatDate(call) });
                case "list":
                    return JSON.stringify({ text: this.formatList(call) });
                case "calendar":
                    return JSON.stringify(this.readCalendar(call.language));
                case "month":
                    return JSON.stringify({ text: this.nameMonth(call) });
                case "day":
                    return JSON.stringify({ text: this.nameDay(call) });
                default:
                    return JSON.stringify({ text: this.nameDayPeriod(call) });
            }
        } catch {
            return JSON.stringify({ code: "failed", message: `The browser could not format the text of the language "${call.language}".` });
        }
    }

    // The value "auto" groups the digits as the language does, so 1234 stays whole in Spanish, while `true` groups every thousand in every language.
    // A number that rounds to zero carries no sign, which "exceptZero" leaves out, and it writes no plus for a number that is not above zero.
    // The digits that the call leaves at -1 come from the style, a minimum alone raises the maximum to it and a maximum alone lowers the minimum to it.
    formatNumber(call) {
        const format = { useGrouping: call.grouping ? "auto" : false };
        if (call.value <= 0) {
            format.signDisplay = "exceptZero";
        }

        if (call.style === "percent") {
            format.style = "percent";
        } else if (call.style === "currency") {
            format.style = "currency";
            format.currency = call.currency;
        } else if (call.style === "compact") {
            format.notation = "compact";
            format.compactDisplay = "short";
            if (call.minimum >= 0 && call.maximum < 0) {
                return this.formatCompact(call, format);
            }
        }

        const fallback = new Intl.NumberFormat(call.language, format).resolvedOptions();
        let minimum = fallback.minimumFractionDigits;
        let maximum = fallback.maximumFractionDigits;
        if (call.minimum >= 0) {
            minimum = call.minimum;
            maximum = Math.max(maximum, minimum);
        }

        if (call.maximum >= 0) {
            maximum = call.maximum;
            minimum = Math.min(minimum, maximum);
        }

        const digits = call.minimum >= 0 || call.maximum >= 0 ? { minimumFractionDigits: minimum, maximumFractionDigits: maximum } : {};
        return new Intl.NumberFormat(call.language, { ...format, ...digits }).format(call.value);
    }

    // The digits of a compact number depend on its size, so a minimum alone takes the place of the digits that the browser picks only for a number that shows fewer.
    formatCompact(call, format) {
        const compact = new Intl.NumberFormat(call.language, format);
        const fraction = compact.formatToParts(call.value).find((part) => part.type === "fraction");
        const shown = fraction === undefined ? 0 : [...fraction.value].length;
        if (shown >= call.minimum) {
            return compact.format(call.value);
        }

        return new Intl.NumberFormat(call.language, { ...format, minimumFractionDigits: call.minimum, maximumFractionDigits: call.minimum }).format(call.value);
    }

    // A moment at a fixed offset is the moment moved by the offset and written in UTC, which every browser formats, while the browsers that name a zone by its offset are recent.
    formatDate(call) {
        const format = { calendar: "gregory" };
        if (call.parts !== "time") {
            format.dateStyle = call.date;
        }

        if (call.parts !== "date") {
            format.timeStyle = "short";
        }

        let milliseconds = call.seconds * 1000;
        if (call.timeZone === "offset") {
            milliseconds += call.offsetSeconds * 1000;
            format.timeZone = "UTC";
        }

        return new Intl.DateTimeFormat(call.language, format).format(new Date(milliseconds));
    }

    formatList(call) {
        const type = call.type === "or" ? "disjunction" : "conjunction";
        return new Intl.ListFormat(call.language, { type, style: "long" }).format(call.items);
    }

    // The week of `Intl.Locale` counts its days from 1 for Monday to 7 for Sunday, through the method of the browsers that follow the current standard or the property of the earlier ones. A browser without it, such as Firefox before 153, answers no first day, which the engine takes from the data of the CLDR.
    readCalendar(language) {
        const locale = new Intl.Locale(language);
        const week = typeof locale.getWeekInfo === "function" ? locale.getWeekInfo() : locale.weekInfo;
        const cycle = new Intl.DateTimeFormat(language, { hour: "numeric" }).resolvedOptions().hourCycle;
        const twentyFour = cycle === "h23" || cycle === "h24";
        return { firstDay: week === undefined ? null : week.firstDay % 7, hourCycle: twentyFour ? "h23" : "h12" };
    }

    // A month alone takes the form that names it on its own, as the heading of a calendar does.
    nameMonth(call) {
        const format = new Intl.DateTimeFormat(call.language, { month: call.width, timeZone: "UTC", calendar: "gregory" });
        return format.format(new Date(Date.UTC(2000, call.month - 1, 1)));
    }

    // The 2nd of January of 2000 was a Sunday, the first day of the count of the engine.
    nameDay(call) {
        const format = new Intl.DateTimeFormat(call.language, { weekday: call.width, timeZone: "UTC" });
        return format.format(new Date(Date.UTC(2000, 0, 2 + call.day)));
    }

    nameDayPeriod(call) {
        const format = new Intl.DateTimeFormat(call.language, { hour: "numeric", hour12: true, timeZone: "UTC" });
        const hour = call.period === "am" ? 9 : 21;
        const parts = format.formatToParts(new Date(Date.UTC(2000, 0, 1, hour)));
        return parts.find((part) => part.type === "dayPeriod").value;
    }
}

// Tells how long ago the browser began the refresh that a frame of the engine belongs to, which leaves out how late the busy thread came to the frame. The browser hands that moment to the callbacks of an animation frame alone, so each frame asks for the one of the next refresh, which runs before the engine since it asked first. A frame outside the animation frames of the page, such as one of a timer while the page hides or one of a session of WebXR, which plays at the pace of its headset, begins as it asks.
class HaylenFrameTimes {
    constructor() {
        this.refresh = null;
        this.asked = false;
        this.held = false;
    }

    hold(value) {
        this.held = value;
        this.refresh = null;
    }

    takeAge() {
        if (this.held) {
            return 0;
        }

        const refresh = this.refresh;
        this.refresh = null;
        if (!this.asked) {
            this.asked = true;
            requestAnimationFrame((time) => this.hear(time));
        }

        return refresh === null ? 0 : Math.max(0, performance.now() - refresh);
    }

    hear(time) {
        this.asked = false;
        this.refresh = this.held ? null : time;
    }
}

// The engine side of the runtime, the one object that the engine calls, as `Module.haylenRuntime`. It reads the options that the page sets in `Module.haylen` before the runtime loads, prepares the launch of the app, and on the page answers the page side, which calls `attachPage` as it loads.
class HaylenRuntime {
    static kProjectBudget = { files: 4096, bytes: 256 * 1024 * 1024 };
    // The file of the zipped package that the page hands over, which `Services::openBundledPackage` of the engine opens.
    static kPackage = "/package.zip";

    static install(module) {
        module.haylenRuntime = new HaylenRuntime(module.haylen ?? {});
    }

    constructor(options) {
        this.options = options;
        this.hostedInWorker = options.hosting === "worker";
        // Only a page that sets `Module.haylen.development` to `true` runs the app in development, on the page as in the dedicated worker, whatever else it sets.
        this.development = options.development === true;
        this.ready = false;
        this.waiting = [];
        this.projectBudget = HaylenRuntime.readProjectBudget(options.projectBudget);
        this.userData = new HaylenUserData(this, options.storageNamespace, options.appGroups);
        this.editor = new HaylenEditorHost(this);
        this.pluginLibraries = new HaylenPluginLibraries(this);
        // Why the first app cannot load, which the engine shows on the screen of that app, or null: the `message` that says it, or the `address` of the package or of the side module of the `plugin` that did not download, with the `reason`.
        this.appRefusal = null;
        this.sockets = new HaylenSockets();
        this.webTransports = new HaylenWebTransports();
        this.contentStore = new HaylenContentStoreLink(this);
        this.downloads = new HaylenDownloads(this);
        this.shaderFiles = new HaylenShaderFiles(this);
        // Whether the splash of the page went away, after which the engine shows every download itself.
        this.splashEnded = false;
        this.mixer = new HaylenMixer(this);
        this.videoDecoder = new HaylenVideoDecoder(this);
        this.videoFrames = new HaylenVideoFrames();
        this.streams = new HaylenStreams(this);
        this.contextLoss = new HaylenContextLoss();
        this.frameTimes = new HaylenFrameTimes();
        this.formatter = new HaylenFormatter();
        this.releaseAddress = "";
        this.page = null;

        Module.preRun = Module.preRun || [];
        Module.postRun = Module.postRun || [];
        Module.postRun.push(() => this.started());
        this.downloads.followStatus();
        this.downloads.instantiateModule();
        Module.preRun.push(() => this.userData.load());
        this.hearFault = (event) => this.refuseFault(event);
        self.addEventListener("error", this.hearFault);
        self.addEventListener("unhandledrejection", this.hearFault);

        this.prepareRelease();
        this.prepareLaunch();

        if (this.hostedInWorker) {
            this.page = new HaylenPageLink(this, options.state);
            this.page.listen();
        }
    }

    // The most files and bytes that the package of a project may hold, which a page sets as `Module.haylen.projectBudget` before the runtime loads, and the edits and zipped packages that would pass either fail with the code `projectBudget`.
    static readProjectBudget(given) {
        const budget = { ...HaylenRuntime.kProjectBudget, ...given };
        if (![budget.files, budget.bytes].every((value) => Number.isSafeInteger(value) && value > 0) || Object.keys(budget).length !== 2) {
            throw new Error("The field \"Module.haylen.projectBudget\" takes \"files\" and \"bytes\" as whole numbers above 0.");
        }

        return budget;
    }

    // Counts the content that the start of the app waits for among the downloads of the page, and returns whether the page shows them, on a splash that follows `onLoadProgress`.
    showStartProgress(loaded, total) {
        const shows = !this.splashEnded && this.page.followsLoadProgress();
        if (shows) {
            this.downloads.follow("haylen-content", loaded, total);
        }

        return shows;
    }

    endSplash(fadeOut) {
        this.splashEnded = true;
        this.page.reportSplashEnded(fadeOut);
    }

    // The page side on the page, which the runtime calls from then on.
    attachPage(page) {
        this.page = page;
    }

    // Work that needs the WebAssembly runtime waits for it.
    whenReady(work) {
        if (this.ready) {
            work();
            return;
        }

        this.waiting.push(work);
    }

    // Holds the start of the app until the work of the dependency `name` releases it, and tells the console at the level of debug messages what the start waits for, so the log of a page whose app never starts names what it stopped at.
    holdStart(name, purpose) {
        console.debug("The start of the app waits for " + purpose + ".");
        addRunDependency(name);
    }

    releaseStart(name, purpose) {
        console.debug("The start of the app no longer waits for " + purpose + ".");
        removeRunDependency(name);
    }

    // A start that cannot go on, such as one without its module, tells the page, which ends its side, and every request of the editor why.
    refuseStart(message) {
        this.editor.refuse(message);
        this.page.refuseStart(message);
    }

    // The WebAssembly module may stop while it starts the engine, such as by an exception that nothing catches, and the module runs inside a promise of Emscripten that nobody awaits. The page then hears it as any other start that cannot go on, instead of waiting without an end.
    refuseFault(event) {
        const fault = event.error ?? event.reason;
        if (!(fault instanceof WebAssembly.RuntimeError)) {
            return;
        }

        console.error(fault.stack ?? fault.message);
        event.preventDefault();
        this.unhearFaults();
        this.refuseStart("Haylen hit an internal error while it started the app, and the browser reported \"" + fault.message + "\". Load the page again, and report the error with the log of the browser if it comes back.");
    }

    unhearFaults() {
        self.removeEventListener("error", this.hearFault);
        self.removeEventListener("unhandledrejection", this.hearFault);
    }

    // The first app plays, so what stops the module from now on is no failure of the start.
    reportStarted(app) {
        this.unhearFaults();
        this.page.reportStarted(app);
    }

    // The app that starts with the page does not load for this reason, while the runtime starts, so an editor still runs another project. The first reason stays.
    refuseApp(refusal) {
        this.appRefusal ??= refusal;
    }

    // The engine writes the sentence, which leaves out what an address keeps secret, such as the token of a signed download.
    refuseDownload(url, reason, plugin) {
        this.refuseApp({ address: HaylenRuntime.absoluteAddress(url), plugin, reason });
    }

    // The whole address of a file that the page names, which a relative one takes from the page. A text that is no address stays as the page wrote it.
    static absoluteAddress(url) {
        try {
            return new URL(url, self.document?.baseURI ?? self.location.href).href;
        } catch {
            return url;
        }
    }

    // The address that the package of `packageUrl` came from, which names an app whose `haylen.json` names no identifier, or an empty text for the other packages of a page. The storage namespace of a page names its project whatever package plays, and the address of an object that the page made holds for one visit alone.
    packageAddress() {
        const { packageData, packageUrl } = this.options;
        if (packageData || !packageUrl || this.userData.storageNamespace !== undefined) {
            return "";
        }

        const address = HaylenRuntime.absoluteAddress(packageUrl);
        return address.startsWith("https:") || address.startsWith("http:") ? address : "";
    }

    started() {
        console.debug("The runtime started the engine, which opens the graphics device of the app.");
        this.ready = true;
        for (const work of this.waiting.splice(0)) {
            work();
        }
    }

    // A protected release reaches the runtime as `Module.haylen.release`: the manifests and the app domain that the page downloaded, which go to `/app` without a copy, the address of the release, where the shards of its content stay and download by range, and the identifier of the app, which names its content store.
    prepareRelease() {
        const release = this.options.release;
        if (!release) {
            return;
        }

        this.releaseAddress = this.hostedInWorker ? release.address : new URL(release.address, document.baseURI).href;
        Module.preRun.push(() => {
            FS.mkdirTree("/app");

            for (const file of release.files) {
                FS.writeFile("/app/" + file.name, HaylenRuntime.view(file.bytes), { canOwn: true });
            }

            this.holdStart("haylen-content-store", "the content store");
            this.contentStore.open(release.identifier).finally(() => this.releaseStart("haylen-content-store", "the content store"));
        });
    }

    // A view of bytes that a page hands over, without a copy.
    static view(bytes) {
        return bytes instanceof ArrayBuffer ? new Uint8Array(bytes) : new Uint8Array(bytes.buffer, bytes.byteOffset, bytes.byteLength);
    }

    // A page that runs the dynamic runtime of the web SDK, such as a web editor, names the side modules of the engine parts of plugins in `Module.haylen.pluginLibraries`, which the player loads before the app starts. A page that already holds the zipped package, such as a loader that downloaded it with a progress bar, hands its bytes over as `Module.haylen.packageData`, which become the file of the package without a copy, and a page can instead name a zipped package with `Module.haylen.packageUrl`, which downloads next to the module before the app starts. The runtime plays it instead of the bundled package. A page that sets `Module.haylen.development` runs the app in development, connected to the development server that `Module.haylen.developmentServer` names, if any, which a page outside development never connects to. The graphics API that `Module.haylen.graphicsApi` names, `webGpu` or `webGl2`, is the one the window tries first, and the list of strings `Module.haylen.arguments` holds the launch arguments of the app, and in development the object `Module.haylen.environment` holds the variables of the environment of the module, such as those of the development environment of plugins.
    prepareLaunch() {
        const options = this.options;
        const launch = [];
        if (options.graphicsApi) {
            launch.push("--graphics-api", options.graphicsApi);
        }

        if (this.development) {
            launch.push("--dev");
        }

        if (this.development && options.developmentServer) {
            launch.push("--dev-server", options.developmentServer);
        }

        // The variables of the development environment reach the environment of the module before its program starts, as the desktops start the process with them.
        if (this.development && options.environment) {
            Module.preRun.push(() => Object.assign(ENV, options.environment));
        }

        if (options.pluginLibraries && options.pluginLibraries.length > 0) {
            launch.push("--plugins", HaylenPluginLibraries.kList);
            this.pluginLibraries.prepare(options.pluginLibraries);
        }

        if (options.arguments && options.arguments.length > 0) {
            launch.push("--", ...options.arguments);
        }

        if (launch.length > 0) {
            Module.arguments = launch;
        }

        if (options.packageData) {
            Module.preRun.push(() => FS.writeFile(HaylenRuntime.kPackage, HaylenRuntime.view(options.packageData), { canOwn: true }));
        } else if (options.packageUrl) {
            this.downloads.downloadPackage(options.packageUrl);
        }
    }

    // What the page side asks of the engine side on the page. In the Worker mode the `HaylenWorkerBridge` of the page side offers the same functions through messages to the worker.
    call(name, returns, types, values) {
        return HaylenEngineCalls.call(name, returns, types, values);
    }

    request(method, params) {
        return this.editor.request(method, params);
    }

    // Loads the engine parts of the plugins of the editor for the next app that runs, as `HaylenPluginLibraries.load` describes.
    loadPluginLibraries(plugins) {
        return new Promise((resolve) => this.whenReady(() => resolve(this.pluginLibraries.load(plugins))));
    }

    isPaused() {
        return Module._haylen_web_paused() === 1;
    }

    connectAudio(device, port) {
        this.mixer.connect(device, port);
    }

    failAudio(device, reason) {
        this.mixer.fail(device, reason);
    }

    mixerStats() {
        return this.mixer.stats();
    }

    openStream(key, kind, args) {
        this.streams.connect(key, kind, args);
    }

    pushVideo(key, source, width, height, time) {
        return this.streams.pushVideo(key, source, width, height, time);
    }

    pushAudio(stream, samples, channels) {
        return this.streams.pushAudio(stream.key, samples, channels);
    }
}

HaylenRuntime.install(Module);
