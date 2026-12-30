// Page side of the Haylen web runtime: what needs the document of the page, which are the input and the size of the canvas, the hidden text fields, the overlay of plugins, the mirror of the UI for screen readers, the clipboard, fullscreen, the pointer lock, the wake lock, the elements of videos, the windows of outputs, the audio contexts and the web modules of plugins. When the module runs on the page, the build includes this script after the engine side of `haylen-runtime.js`. In the Worker mode the page loads this script alone, and it starts the module in a dedicated worker, which it hands the canvas as an `OffscreenCanvas` and reaches through messages.
// Pages talk to the running app through `Module.haylen`, where the page side alone writes the API of the runtime: native bridge handlers, the contexts of plugin modules with their overlay over the canvas, the versioned editor contract of `Module.haylen.editor`, which edits the package of the app and runs it again without reloading the page, and development with hot reload. The page writes its options and the `onLog`, `onError`, `onLoadProgress`, `onStarted`, `onSplashEnded`, `onStopped`, `onStats`, `onReloaded`, `onLogPoint` and `onTurnDevice` callbacks there. The page side itself lives in `Module.haylenPage`.

// The system services of the engine: what the browser tells about the device, its network, its color scheme, its accessibility preferences, its languages, its battery and its time zone. The engine reads the device once, and each other report reaches it while its observer in the engine follows it through `Module.haylenRuntime.page.device`. The details of `navigator.userAgentData` and the battery arrive asynchronously, so the page reads them before the runtime starts.
class HaylenDevice {
    // The system colors of CSS that forced colors set, in the order of the roles of the engine.
    static kSystemColors = ["Canvas", "CanvasText", "LinkText", "GrayText", "Highlight", "HighlightText", "ButtonFace", "ButtonText"];

    constructor(page) {
        this.page = page;
        this.details = {};
        this.battery = null;
        // The controller of each report that the page follows, which ends its listeners.
        this.following = new Map();
        this.darkScheme = matchMedia("(prefers-color-scheme: dark)");
        this.reducedMotion = matchMedia("(prefers-reduced-motion: reduce)");
        this.highContrast = matchMedia("(prefers-contrast: more)");
        this.reducedTransparency = matchMedia("(prefers-reduced-transparency: reduce)");
        this.forcedColors = matchMedia("(forced-colors: active)");
        this.handheld = matchMedia("(hover: none) and (pointer: coarse)");
    }

    read() {
        const agent = navigator.userAgentData;
        const details = agent && agent.getHighEntropyValues ? agent.getHighEntropyValues(["platformVersion", "model"]) : Promise.resolve({});
        const battery = navigator.getBattery ? navigator.getBattery() : Promise.resolve(null);
        return Promise.allSettled([details, battery]).then(([detailsResult, batteryResult]) => {
            this.details = detailsResult.status === "fulfilled" ? detailsResult.value : {};
            this.battery = batteryResult.status === "fulfilled" ? batteryResult.value : null;
        });
    }

    // The engine reads the device once, as JSON with the keys of `haylen.system.info()` and without the values the browser does not tell.
    systemInfo() {
        const details = this.details;
        const memory = navigator.deviceMemory;
        return JSON.stringify({
            osVersion: details.platform && details.platformVersion ? details.platform + " " + details.platformVersion : undefined,
            deviceModel: details.model || undefined,
            cpuCores: navigator.hardwareConcurrency || undefined,
            memoryBytes: memory ? Math.round(memory * 1073741824) : undefined,
        });
    }

    // The browser lists the languages of its settings, most preferred first, and older browsers name only one. The engine reads them when it starts, and the page reports every later change.
    languages() {
        const languages = navigator.languages && navigator.languages.length > 0 ? [...navigator.languages] : [navigator.language];
        return JSON.stringify(languages);
    }

    reportTheme() {
        this.page.callEngine("haylen_web_theme", ["number"], [this.darkScheme.matches ? 1 : 0]);
    }

    reportTimeZone() {
        this.page.callEngine("haylen_web_time_zone", ["string"], [Intl.DateTimeFormat().resolvedOptions().timeZone || ""]);
    }

    reportLanguages() {
        this.page.callEngine("haylen_web_languages", ["string"], [this.languages()]);
    }

    // The text scale is the default font size of the browser, which the user sets in its preferences, over the usual 16 pixels, and it grows text of every size alike. The zoom of the page needs no scale of its own, since it scales the whole canvas through the device pixel ratio. Browsers without the media queries of reduced transparency report no preference. While the browser forces colors, the page reads the eight system colors from a probe that the forced colors leave alone and hands them over as a JSON array of `0xAARRGGBB` numbers, and as an empty text while it does not.
    reportAccessibility() {
        const probe = document.createElement("div");
        probe.style.cssText = "position:absolute;visibility:hidden;font-size:medium;forced-color-adjust:none";
        document.body.appendChild(probe);
        const fontSize = parseFloat(getComputedStyle(probe).fontSize) || 16;
        const forcedColors = this.forcedColors.matches ? JSON.stringify(HaylenDevice.kSystemColors.map((keyword) => HaylenDevice.readColor(probe, keyword))) : "";
        probe.remove();
        const preferences = [fontSize / 16, this.reducedMotion.matches ? 1 : 0, this.highContrast.matches ? 1 : 0, this.reducedTransparency.matches ? 1 : 0, forcedColors];
        this.page.callEngine("haylen_web_accessibility", ["number", "number", "number", "number", "string"], preferences);
    }

    // The computed color of an element is its red, green and blue from 0 to 255 with an alpha from 0 to 1, which the probe takes from the system color keyword.
    static readColor(probe, keyword) {
        probe.style.color = keyword;
        const channels = getComputedStyle(probe).color.match(/[\d.]+/g).map(Number);
        const alpha = channels.length > 3 ? channels[3] : 1;
        const bytes = [channels[0], channels[1], channels[2], alpha * 255].map((channel) => Math.round(channel));
        return ((bytes[3] << 24) | (bytes[0] << 16) | (bytes[1] << 8) | bytes[2]) >>> 0;
    }

    // A browser that cannot read the battery reports a full one on mains power, which is also how it reports a device without a battery.
    reportBattery() {
        const battery = this.battery;
        const full = battery.level >= 1 && battery.chargingTime === 0;
        this.page.callEngine("haylen_web_battery", ["number", "number", "number"], [battery.level, battery.charging ? 1 : 0, full ? 1 : 0]);
    }

    reportNetwork() {
        this.page.callEngine("haylen_web_network", ["number"], [navigator.onLine ? 1 : 0]);
    }

    // Follows one report of the system from the moment its observer in the engine starts to observe it, which is when the engine starts in a runtime on the page and before the worker runs its runtime in the Worker mode, and reports it at once and whenever it changes until the observer stops. The engine reads the languages itself as it starts to observe them, so the page reports only their changes.
    follow(report) {
        const controller = new AbortController();
        const options = { signal: controller.signal };
        this.following.set(report, controller);
        switch (report) {
        case "network":
            window.addEventListener("online", () => this.reportNetwork(), options);
            window.addEventListener("offline", () => this.reportNetwork(), options);
            this.reportNetwork();
            return;
        case "timeZone":
            // Browsers announce no change of the time zone, so the page reads it again whenever the person comes back to it, which is when the system may have changed it.
            window.addEventListener("focus", () => this.reportTimeZone(), options);
            document.addEventListener("visibilitychange", () => {
                if (document.visibilityState === "visible") {
                    this.reportTimeZone();
                }
            }, options);
            this.reportTimeZone();
            return;
        case "theme":
            this.darkScheme.addEventListener("change", () => this.reportTheme(), options);
            this.reportTheme();
            return;
        case "languages":
            window.addEventListener("languagechange", () => this.reportLanguages(), options);
            return;
        case "accessibilitySettings":
            for (const query of [this.reducedMotion, this.highContrast, this.reducedTransparency, this.forcedColors]) {
                query.addEventListener("change", () => this.reportAccessibility(), options);
            }

            // Browsers announce no change of their default font size or of the colors of a contrast theme that stays on, so the page reads them again whenever the person comes back to it.
            window.addEventListener("focus", () => this.reportAccessibility(), options);
            this.reportAccessibility();
            return;
        case "battery":
            this.followBattery(options);
            return;
        default:
            throw new Error("The page and the runtime come from different builds of Haylen, since the page cannot follow \"" + report + "\" for the app. Upload every file of the runtime from one build and load the page again.");
        }
    }

    // A browser without the Battery Status API reports no battery, so the battery stays unknown.
    followBattery(options) {
        if (this.battery === null) {
            return;
        }

        for (const type of ["levelchange", "chargingchange", "chargingtimechange"]) {
            this.battery.addEventListener(type, () => this.reportBattery(), options);
        }

        this.reportBattery();
    }

    // Stops following the report, once its observer in the engine stopped.
    stop(report) {
        this.following.get(report).abort();
        this.following.delete(report);
    }

    // Stops following every report, once the worker whose observers followed them ended without stopping them.
    stopEvery() {
        for (const controller of this.following.values()) {
            controller.abort();
        }

        this.following.clear();
    }
}

// Parameters, results and events cross as JSON with the bytes of every `ArrayBuffer` and `ArrayBuffer` view, such as a `Uint8Array`, in buffers of their own that the JSON refers to as `{"$bytes": N}`, so binary data never turns into text. A `VarnDataView` crosses as the token of its view, which shares the memory of the heap without a copy, and the payload lists the views so a sender that keeps the payload keeps them. In the Worker mode the heap lives in the worker, so the page has no data views, and a view of the engine that reaches the page fails the call or the screen that carries it with the code `unsupported`.
class HaylenPayloads {
    constructor(viewClass) {
        this.viewClass = viewClass;
    }

    static isViewToken(value) {
        return value !== null && typeof value === "object" && Object.hasOwn(value, "$view");
    }

    static releaseViews(views) {
        views.forEach((view) => view.release());
    }

    // An error whose code is a text keeps its code and data, and any other error fails with the code `exception` and its name in `data.type`, as on the other platforms. A `DOMException` carries a number as its code, a legacy of the DOM that names no failure.
    static describeFailure(error) {
        const message = String(error && error.message ? error.message : error);
        if (error && typeof error.code === "string") {
            return { message, code: error.code, data: error.data };
        }

        return { message, code: "exception", data: { type: error && error.name ? error.name : typeof error } };
    }

    prepare(item, buffers, views) {
        if (this.viewClass !== null && item instanceof this.viewClass) {
            views.push(item);
            return item.token();
        }

        if (item instanceof ArrayBuffer || ArrayBuffer.isView(item)) {
            buffers.push(item instanceof ArrayBuffer ? new Uint8Array(item) : new Uint8Array(item.buffer, item.byteOffset, item.byteLength));
            return { $bytes: buffers.length - 1 };
        }

        if (Array.isArray(item)) {
            return item.map((element) => this.prepare(element, buffers, views));
        }

        if (item !== null && typeof item === "object" && typeof item.toJSON !== "function") {
            return Object.fromEntries(Object.entries(item).map(([key, element]) => [key, this.prepare(element, buffers, views)]));
        }

        return item;
    }

    encode(value, views = []) {
        const buffers = [];
        const json = JSON.stringify(this.prepare(value === undefined ? null : value, buffers, views));
        return { json: json === undefined ? "null" : json, buffers, views };
    }

    // A result or a failure as the engine reads it. A result that JSON cannot carry, such as one with a `BigInt` or a cycle, fails with the reason, as a handler that threw does, and lets go of the views that it handed over.
    encodeAnswer(ok, value) {
        const views = [];
        try {
            if (!ok) {
                return { ok, json: JSON.stringify(value), buffers: [], views };
            }

            const encoded = this.encode(value, views);
            return { ok, ...encoded };
        } catch (error) {
            HaylenPayloads.releaseViews(views);
            return { ok: false, json: JSON.stringify(HaylenPayloads.describeFailure(error)), buffers: [], views: [] };
        }
    }

    // Every `{"$bytes": N}` of the JSON becomes buffer `N`, a `Uint8Array`, and every token a `VarnDataView` with a reference of its own, which `acquired` lists so its owner releases it. The engine keeps the views of the JSON alive while it hands the JSON over, so the decode runs before that returns.
    decode(json, buffers, acquired) {
        return JSON.parse(json, (key, value) => this.revive(value, buffers, acquired));
    }

    revive(value, buffers, acquired) {
        if (HaylenPayloads.isViewToken(value) && this.viewClass === null) {
            throw Object.assign(new Error("The memory of the engine stays in its worker in the Worker mode, so a data view of the app cannot reach the web part of a plugin on the page."), { code: "unsupported" });
        }

        if (HaylenPayloads.isViewToken(value)) {
            const view = this.viewClass.acquire(value);
            if (view === null) {
                throw new Error(`The data view ${value.$view} was gone before the page received it.`);
            }

            acquired.push(view);
            return view;
        }

        const index = value !== null && typeof value === "object" && !Array.isArray(value) && Object.keys(value).length === 1 ? value.$bytes : undefined;
        return Number.isInteger(index) && index >= 0 && index < buffers.length ? buffers[index] : value;
    }
}

// The page side of the platform bridge: the handlers that the web modules of plugins add for the methods of the app, the calls that wait for them and the events that the plugins send the app.
class HaylenBridge {
    // The events of each name that wait for the first app, the newest of them, so a plugin that goes on sending while no app starts never fills the memory.
    static kKeptEventsPerName = 32;

    constructor(page) {
        this.page = page;
        this.handlers = new Map();
        // The abort controllers of the calls that wait for their handler, so a cancel reaches the handler and its late answer is dropped.
        this.pending = new Map();
        this.events = [];
        this.appStarted = false;
    }

    // Adds or replaces the async handler of a platform method, until the connection that it returns ends or a later handler of the method replaces it. The handler receives the parsed params and a context with the id of the call and a signal that aborts when the app cancels the call or its timeout passes, and it returns any JSON value. A thrown error fails the call with its message and its code and data, or with the code `exception` when it has no code.
    addHandler(method, handler) {
        this.handlers.set(method, handler);
        return new HaylenConnection(() => {
            if (this.handlers.get(method) === handler) {
                this.handlers.delete(method);
            }
        });
    }

    sendEvent(event, json, buffers, flags) {
        this.page.callEngine("haylen_web_emit", ["string", "string", "buffers", "number"], [event, json, buffers, flags]);
    }

    // Sends an event to the app, which receives it through `haylen.platform.on`, with `ArrayBuffer` and `Uint8Array` values as bytes. An event that nothing listens to is dropped, unless `options.retain` is `true`: then it waits for the first listener of its name. The events of a name with `options.batched` that arrive in one frame reach the app as one list in order. Events sent while no app runs, before the first app started or while an app restarts, reach the next app once it starts, up to 32 of each name with the oldest dropped first.
    emit(event, payload, options) {
        const encoded = this.page.payloads.encode(payload);
        const flags = (options && options.retain ? 1 : 0) | (options && options.batched ? 2 : 0);
        if (!this.appStarted) {
            const kept = this.events.filter((entry) => entry.event === event);
            if (kept.length === HaylenBridge.kKeptEventsPerName) {
                HaylenPayloads.releaseViews(kept[0].views);
                this.events.splice(this.events.indexOf(kept[0]), 1);
            }

            this.events.push({ event, json: encoded.json, buffers: encoded.buffers.map((buffer) => buffer.slice()), views: encoded.views.map((view) => view.retain()), flags });
            return;
        }

        this.sendEvent(event, encoded.json, encoded.buffers, flags);
    }

    // The first app that starts takes the events that waited for it.
    startApp() {
        if (this.appStarted) {
            return;
        }

        this.appStarted = true;
        queueMicrotask(() => {
            for (const entry of this.events.splice(0)) {
                this.sendEvent(entry.event, entry.json, entry.buffers, entry.flags);
                HaylenPayloads.releaseViews(entry.views);
            }
        });
    }

    // Hands the app a link that opened the page, such as a link of a URL scheme of a plugin that the address of the page stands in for. The app hears it as `linkOpened`, as a link reaches the app on the other platforms, so a link that arrives while a launched app plays ends that app and reaches the app that launched it.
    openLink(url) {
        this.page.whenReady(() => this.page.callEngine("haylen_web_open_link", ["string"], [String(url)]));
    }

    reply(call, ok, value) {
        if (!this.pending.delete(call)) {
            return;
        }

        const encoded = this.page.payloads.encodeAnswer(ok, value);
        this.page.callEngine("haylen_web_resolve", ["number", "number", "string", "buffers"], [call, encoded.ok ? 1 : 0, encoded.json, encoded.buffers]);
        HaylenPayloads.releaseViews(encoded.views);
    }

    // The handler receives the bytes of the app as `Uint8Array` values in its parameters and its views as `VarnDataView` values, and its result carries `ArrayBuffer` and `Uint8Array` values as bytes and `VarnDataView` values as views. Failures carry JSON alone. The views of the parameters belong to the call until its handler settles, even after a cancel, so a handler keeps one longer with `retain`, and a view in the result is handed over to the engine, so a handler that still needs it returns a `retain` of it.
    dispatch(call, method, params, buffers) {
        const handler = this.handlers.get(method);
        const controller = new AbortController();
        this.pending.set(call, controller);

        if (!handler) {
            this.reply(call, false, { message: "Nothing answers \"" + method + "\" on this platform. Check that \"plugins\" of \"haylen.json\" lists the plugin that adds it, that the plugin supports this platform and that the name is right.", code: "noHandler" });
            return;
        }

        // Browsers without the User Activation API leave their own APIs to refuse a call that comes too late.
        if (this.page.plugins.needsActivation(method) && navigator.userActivation && !navigator.userActivation.isActive) {
            this.reply(call, false, { message: "The method \"" + method + "\" runs only shortly after the person touches, clicks or presses a key, and that moment passed. Call it from the handler of that input.", code: "denied" });
            return;
        }

        const views = [];
        let decoded;
        try {
            decoded = this.page.payloads.decode(params, buffers, views);
        } catch (error) {
            HaylenPayloads.releaseViews(views);
            this.reply(call, false, HaylenPayloads.describeFailure(error));
            return;
        }

        // The handler starts after the frame that made the call, and a cancel in that frame keeps it from starting, as on the other platforms.
        queueMicrotask(() => this.run(call, handler, decoded, views, controller.signal));
    }

    async run(call, handler, decoded, views, signal) {
        if (signal.aborted) {
            HaylenPayloads.releaseViews(views);
            return;
        }

        try {
            this.reply(call, true, await handler(decoded, { call, signal }));
        } catch (error) {
            this.reply(call, false, HaylenPayloads.describeFailure(error));
        } finally {
            HaylenPayloads.releaseViews(views);
        }
    }

    cancel(call) {
        const controller = this.pending.get(call);
        if (controller) {
            this.pending.delete(call);
            controller.abort();
        }
    }

    // The calls whose handler still works when the runtime ends hear it through their signal, since no app waits for their answers.
    cancelEvery() {
        for (const call of [...this.pending.keys()]) {
            this.cancel(call);
        }
    }
}

// Screens of plugins: the openers by `<plugin>.<name>`, the screen that shows, and the session storage entry where a redirect keeps its screen for the page that comes back. Every screen has a random token, which the pages of a popup or a redirect carry back to name the screen they answer.
class HaylenPluginScreens {
    static kStorageKey = "haylen.screen";
    static kPopupWatchMilliseconds = 250;

    constructor(page) {
        this.page = page;
        this.openers = new Map();
        this.current = null;
    }

    static failure(message, code) {
        return Object.assign(new Error(message), { code });
    }

    // Adds the opener of the screen `<plugin>.<name>`, until the connection that it returns ends or a later opener of the screen replaces it.
    add(key, open) {
        this.openers.set(key, open);
        return new HaylenConnection(() => {
            if (this.openers.get(key) === open) {
                this.openers.delete(key);
            }
        });
    }

    follow() {
        this.page.listen(window, "message", (event) => this.receiveAnswer(event.data, (screen) => screen.origins.includes(event.origin) && event.source === screen.popup));

        if (typeof BroadcastChannel !== "undefined") {
            const channel = new BroadcastChannel("haylen-screens");
            channel.onmessage = (event) => this.receiveAnswer(event.data, () => true);
            this.page.whenEnded(() => channel.close());
        }

        this.page.listen(window, "pageshow", (event) => this.pageShown(event));
    }

    // Ends the screen that shows once, which uncovers the app. A result carries `ArrayBuffer` and `Uint8Array` values as bytes and hands its `VarnDataView` values over to the engine, and a failure carries JSON alone.
    end(screen, ok, value) {
        if (this.current !== screen) {
            return;
        }

        this.current = null;
        clearInterval(screen.watch);

        if (screen.popup && !screen.popup.closed) {
            screen.popup.close();
        }

        const encoded = this.page.payloads.encodeAnswer(ok, value);
        this.page.callEngine("haylen_web_finish_screen", ["number", "number", "string", "buffers"], [screen.id, encoded.ok ? 1 : 0, encoded.json, encoded.buffers]);
        HaylenPayloads.releaseViews(encoded.views);
    }

    // A popup answers with `{haylenScreen: token, result}` or `{haylenScreen: token, error: {message, code, data}}`, which its page posts to the opener, from an origin the screen trusts, or on the `BroadcastChannel` `haylen-screens`, which only pages of this origin reach and which works even when the popup lost its opener.
    receiveAnswer(data, trusted) {
        const screen = this.current;
        if (!screen || !screen.answer || data === null || typeof data !== "object" || data.haylenScreen !== screen.token || !trusted(screen)) {
            return;
        }

        if ("error" in data) {
            const error = data.error;
            screen.answer.reject(Object.assign(new Error(String(error && error.message ? error.message : error)), { code: error && error.code, data: error && error.data }));
        } else {
            screen.answer.resolve(data.result === undefined ? null : data.result);
        }
    }

    // A page that the browser brings back from its cache after a redirect never got the result of the screen, whose app still waits for it.
    pageShown(event) {
        const screen = this.current;
        if (!event.persisted || !screen || !screen.redirected) {
            return;
        }

        try {
            sessionStorage.removeItem(HaylenPluginScreens.kStorageKey);
        } catch (error) {
            console.warn("The session storage could not forget the screen: " + error.message);
        }

        this.end(screen, false, { message: "The page came back without the result of the screen.", code: "cancelled" });
    }

    // Opens a popup inside the activation of the tap that asked for the screen and returns a promise of its answer, which fails with the code `popupBlocked` when the browser blocks the popup and with the code `cancelled` when the popup closes without an answer.
    openPopup(screen, url, options) {
        const settings = { width: 480, height: 640, origin: location.origin, ...options };
        const left = Math.max(0, (window.screenX || 0) + ((window.outerWidth || settings.width) - settings.width) / 2);
        const top = Math.max(0, (window.screenY || 0) + ((window.outerHeight || settings.height) - settings.height) / 2);
        const features = "popup,width=" + settings.width + ",height=" + settings.height + ",left=" + Math.round(left) + ",top=" + Math.round(top);
        const popup = window.open(url, "haylen-screen-" + screen.token, features);
        if (!popup) {
            return Promise.reject(HaylenPluginScreens.failure("The browser blocked the popup of the screen. Browsers open popups only right after a click, a tap or a key press of the person.", "popupBlocked"));
        }

        screen.popup = popup;
        screen.origins = [location.origin, new URL(settings.origin, location.href).origin];
        return new Promise((resolve, reject) => {
            screen.answer = { resolve, reject };
            screen.watch = setInterval(() => HaylenPluginScreens.watchPopup(screen, reject), HaylenPluginScreens.kPopupWatchMilliseconds);
        });
    }

    static watchPopup(screen, reject) {
        if (screen.popup.closed) {
            clearInterval(screen.watch);
            reject(HaylenPluginScreens.failure("The popup closed before it answered.", "cancelled"));
        }
    }

    // Keeps the screen where the page that comes back finds it, and leaves the page for the address.
    redirect(screen, url) {
        try {
            const record = { id: screen.id, plugin: screen.plugin, screen: screen.name, token: screen.token, state: JSON.parse(screen.state) };
            sessionStorage.setItem(HaylenPluginScreens.kStorageKey, JSON.stringify(record));
        } catch (error) {
            this.end(screen, false, { message: "The session storage could not keep the screen for the redirect: " + error.message, code: "storageUnavailable" });
            return;
        }

        screen.redirected = true;
        location.assign(url);
    }

    // Opens the screen of a plugin in the frame that follows the tap that asked for it, while the tap still counts as an activation, so the opener may open a popup at once. A screen without an opener fails with the code `noHandler`.
    open(id, plugin, name, params, buffers, state) {
        const token = crypto.randomUUID ? crypto.randomUUID() : String(Math.random()).slice(2) + String(Date.now());
        const screen = { id, plugin, name, state, token, controller: new AbortController(), popup: null, origins: [], watch: null, answer: null, redirected: false };
        this.current = screen;
        const opener = this.openers.get(plugin + "." + name);
        if (!opener) {
            this.end(screen, false, { message: "Nothing opens the screen \"" + name + "\" of the plugin \"" + plugin + "\" on this platform. Check that \"plugins\" of \"haylen.json\" lists the plugin, that it supports this platform and that the name is right.", code: "noHandler" });
            return;
        }

        const handle = {
            id,
            name,
            token,
            signal: screen.controller.signal,
            resolve: (value) => this.end(screen, true, value),
            reject: (error) => this.end(screen, false, HaylenPayloads.describeFailure(error)),
            popup: (url, options) => this.openPopup(screen, url, options),
            redirect: (url) => this.redirect(screen, url),
        };
        // The views of the parameters live until the opener returns, so an opener keeps one longer with `retain`.
        const views = [];
        try {
            const returned = opener(this.page.payloads.decode(params, buffers, views), handle);
            if (returned && typeof returned.then === "function") {
                returned.then(undefined, handle.reject);
            }
        } catch (error) {
            handle.reject(error);
        } finally {
            HaylenPayloads.releaseViews(views);
        }
    }

    // The app gave the screen up: its opener hears it through the signal, a popup of the screen closes, and the screen ends as `cancelled`.
    cancel(id) {
        const screen = this.current;
        if (screen && screen.id === id) {
            screen.controller.abort();
            this.end(screen, false, { message: "The app gave the screen up.", code: "cancelled" });
        }
    }

    // The screen that still shows when the runtime ends goes with it, since no app waits for its answer.
    release() {
        if (this.current !== null) {
            this.cancel(this.current.id);
        }
    }

    // The screen that a redirect of the plugin left before this page loaded, which the plugin ends once it read the result from the address of the page. Its end reaches the app as the retained event `<plugin>.screenRestored` with the state that the app gave.
    takeRestored(plugin) {
        let record = null;
        try {
            record = JSON.parse(sessionStorage.getItem(HaylenPluginScreens.kStorageKey));
        } catch (error) {
            console.warn("The session storage could not tell whether a redirect left a screen: " + error.message);
            return null;
        }

        if (!record || record.plugin !== plugin) {
            return null;
        }

        sessionStorage.removeItem(HaylenPluginScreens.kStorageKey);
        const restored = { settled: false };
        const restore = (ok, value) => this.restore(record, restored, ok, value);
        return { id: record.id, name: record.screen, token: record.token, resolve: (value) => restore(true, value), reject: (error) => restore(false, HaylenPayloads.describeFailure(error)) };
    }

    restore(record, restored, ok, value) {
        if (restored.settled) {
            return;
        }

        restored.settled = true;
        const encoded = this.page.payloads.encodeAnswer(ok, value);
        const buffers = encoded.buffers.map((buffer) => buffer.slice());
        this.page.whenReady(() => {
            const values = [record.plugin, record.screen, JSON.stringify(record.state), encoded.ok ? 1 : 0, encoded.json, buffers];
            this.page.callEngine("haylen_web_restore_screen", ["string", "string", "string", "number", "string", "buffers"], values);
            HaylenPayloads.releaseViews(encoded.views);
        });
    }
}

// What a plugin needs from the page: a secure context, an API of the browser, which is a path of properties from the global object such as `navigator.contacts`, and a feature that the permissions policy of the page allows. Each missing requirement logs once per plugin, and none of them has a file of a project that adds it, so `file` stays empty, while `snippet` holds the text that allows a feature of the permissions policy.
class HaylenRequirements {
    static kKinds = ["secureContext", "api", "permissionsPolicy"];

    constructor(page) {
        this.page = page;
        this.reported = new Set();
    }

    static hasApi(path) {
        return path.split(".").reduce((value, part) => (value === undefined || value === null ? undefined : value[part]), globalThis) != null;
    }

    // Browsers that do not tell the policy of the page, such as Firefox and Safari, and a policy that does not govern the feature, which then allows it nowhere, leave the error of the API to tell instead.
    static allowsFeature(feature) {
        const policy = document.permissionsPolicy || document.featurePolicy;
        return !policy || !policy.features().includes(feature) || policy.allowsFeature(feature);
    }

    // A page inside a frame gets a feature from the `allow` attribute of its frame, and a page on its own from the `Permissions-Policy` header it comes with.
    static describe(kind, name) {
        if (kind === "secureContext") {
            return { entry: { kind, name, file: "", snippet: "" }, summary: "a secure context", instructions: "Serve the page over \"https\" or from \"localhost\"." };
        }

        if (kind === "api") {
            return { entry: { kind, name, file: "", snippet: "" }, summary: "the API \"" + name + "\"", instructions: "Run the app in a browser that offers it." };
        }

        const framed = window.self !== window.top;
        const snippet = framed ? "allow=\"" + name + "\"" : "Permissions-Policy: " + name + "=(self)";
        const instructions = framed ? "Add \"" + snippet + "\" to the \"<iframe>\" that embeds the page." : "Send \"" + snippet + "\" with the page.";
        return { entry: { kind, name, file: "", snippet }, summary: "the permissions policy feature \"" + name + "\"", instructions };
    }

    // Throws a failure with the code `unsupported`, whose data lists each missing requirement in `missing` as `{kind, name, file, snippet}`, after it logged each missing one once.
    require(id, needs) {
        for (const key of Object.keys(needs)) {
            if (!HaylenRequirements.kKinds.includes(key)) {
                throw new TypeError("A plugin requires \"secureContext\", \"api\" or \"permissionsPolicy\", not \"" + key + "\".");
            }
        }

        const failure = this.findMissing("The plugin \"" + id + "\"", id, needs);
        if (failure) {
            throw Object.assign(new Error(failure.message), { code: "unsupported", data: { missing: failure.missing } });
        }
    }

    // Returns what the page lacks of the needs of an owner, as the sentence that names it and the list of `{kind, name, file, snippet}`, after it logged each missing one once, or nothing when the page holds everything.
    findMissing(owner, key, needs) {
        const missing = [];
        if (needs.secureContext && !window.isSecureContext) {
            missing.push(HaylenRequirements.describe("secureContext", "https"));
        }

        for (const api of [].concat(needs.api || []).filter((path) => !HaylenRequirements.hasApi(path))) {
            missing.push(HaylenRequirements.describe("api", api));
        }

        for (const feature of [].concat(needs.permissionsPolicy || []).filter((name) => !HaylenRequirements.allowsFeature(name))) {
            missing.push(HaylenRequirements.describe("permissionsPolicy", feature));
        }

        if (missing.length === 0) {
            return null;
        }

        for (const requirement of missing) {
            this.reportOnce(owner, key, requirement);
        }

        const summaries = missing.map((requirement) => requirement.summary);
        const list = summaries.length === 1 ? summaries[0] : summaries.slice(0, -1).join(", ") + " and " + summaries[summaries.length - 1];
        return { message: owner + " needs " + list + ", which the page lacks.", missing: missing.map((requirement) => requirement.entry) };
    }

    reportOnce(owner, key, requirement) {
        const reported = key + "\n" + requirement.entry.kind + "\n" + requirement.entry.name;
        if (this.reported.has(reported)) {
            return;
        }

        this.reported.add(reported);
        const message = owner + " needs " + requirement.summary + ", which the page lacks, so the calls that need it fail with the code \"unsupported\". " + requirement.instructions;
        console.warn(message);
        this.page.notify("onLog", "warning", message);
    }
}

// The web parts of plugins by id, each with the listeners of its context that hear app errors and the methods that the browser runs only shortly after an input of the person. Their ids are the plugins whose native part runs on the web.
class HaylenPlugins {
    constructor(page) {
        this.page = page;
        this.plugins = new Map();
        this.imported = null;
        // The loads of the classic scripts of the SDKs of plugins by their addresses, so every address loads once, whichever plugins name it.
        this.scripts = new Map();
        // The plugins that started, in the order they started, which `stop` ends in reverse.
        this.started = [];
        // The last request `plugins` of the editor, which the next one waits for.
        this.loading = Promise.resolve();
        // The failure of what loads or starts once the runtime ended, and the promise that rejects with it, so no request waits for a module that never answers.
        this.ended = null;
        this.ending = new Promise((resolve, reject) => {
            this.reportEnd = reject;
        });
        this.ending.catch(() => undefined);
        // The listeners of the events of the engine by the name of each event, so the engine hands the page one event however many modules hear it.
        this.listeners = new Map();
        // A page that the browser unloads for good stops the plugins, while a page that it keeps in its cache keeps them.
        this.page.listen(window, "pagehide", (event) => {
            if (!event.persisted) {
                this.stop();
            }
        });
    }

    // Starts reading the list at `address`, loading the scripts of the SDKs that it names and importing its web modules at once, while the runtime and its module still download and compile. The result settles as the modules or the failure, which `holdStart` reports.
    importList(address) {
        this.imported = this.importModules(new URL(address, document.baseURI)).then(
            (modules) => ({ modules }),
            (error) => ({ error }),
        );
    }

    // Holds the start of the app until the modules imported and their plugins started, in the order of the list, which puts every plugin after the plugins it requires. A list that cannot be read, a module that fails to import or a `start` that fails keeps the app from starting and reports why.
    holdStart() {
        Module.addRunDependency("haylen-plugins");
        this.start().then(
            () => Module.removeRunDependency("haylen-plugins"),
            (error) => {
                if (this.ended === null) {
                    this.page.engine.refuseStart(error.message);
                }
            },
        );
    }

    // Ends the web parts and the editor modules with the runtime, for the reason that the requests of the editor fail with: every module that started stops and lets go of what its context holds, and a module that still loads never starts, or stops as soon as its start ended.
    end(code, message) {
        this.ended = HaylenEditor.failure(code, message);
        this.reportEnd(this.ended);
        return this.unload();
    }

    checkRunning() {
        if (this.ended !== null) {
            throw this.ended;
        }
    }

    // The import map of the page, which the tooling writes into its head, resolves `haylen-plugin:<id>` to the web module of each plugin, so the module of a plugin that depends on another shares one instance of it.
    async importModules(address) {
        const response = await fetch(address);
        if (!response.ok) {
            throw new Error("The list of the plugins \"" + address.href + "\" could not be downloaded, and the server answered " + response.status + ". Upload every file of the site again.");
        }

        const { plugins } = await response.json();
        const scripts = plugins.flatMap((plugin) => (plugin.scripts || []).map((script) => this.loadScript(plugin.id, script, address)));
        const modules = plugins.map((plugin) => HaylenPlugins.importModule(plugin, plugin.module, address));
        const [imported] = await Promise.all([Promise.all(modules), Promise.all(scripts)]);
        return imported;
    }

    // Loads a classic script of an SDK once for its address, with the hash that its content must match, in the order the plugins name them, so a script runs after the scripts named before it. A script whose content does not match its hash does not run, and its plugin does not load.
    loadScript(id, script, address) {
        const url = new URL(script.src, address).href;
        if (this.scripts.has(url)) {
            return this.scripts.get(url);
        }

        const loaded = new Promise((resolve, reject) => {
            const element = document.createElement("script");
            element.src = url;
            element.integrity = script.integrity;
            element.crossOrigin = "anonymous";
            element.async = false;
            element.onload = resolve;
            element.onerror = () => reject(new Error("The script \"" + url + "\" of the plugin \"" + id + "\" did not load: the server refused it, or its content does not match its hash \"" + script.integrity + "\"."));
            document.head.appendChild(element);
        });
        this.scripts.set(url, loaded);
        return loaded;
    }

    // Starts the plugins of the list of the page once their modules imported.
    async start() {
        const { modules, error } = await this.imported;
        if (error) {
            throw error;
        }

        try {
            await this.startModules(modules);
        } catch (failure) {
            if (this.ended !== null) {
                await this.unload();
            }

            throw failure;
        }
    }

    // Makes the class of every module once and starts it with its context, in the order of the modules, awaiting the promise that `start` may return: the context of the plugin for a web module, and a context of the editor for an editor module.
    async startModules(modules) {
        for (const { plugin, PluginClass, editor } of modules) {
            this.checkRunning();
            const context = editor ? new HaylenEditorContext(this.page, plugin.id, plugin.parameters) : this.createContext(plugin.id, plugin.parameters, plugin.userActivation);
            try {
                const instance = new PluginClass();
                await instance.start(context);
                this.started.push({ id: plugin.id, instance, context });
            } catch (error) {
                context.close();
                const subject = editor ? "The editor module of the plugin \"" : "The plugin \"";
                throw new Error(subject + plugin.id + "\" could not be started: " + (error.message || error));
            }
        }

        this.checkRunning();
    }

    // The request `plugins` of the editor contract, which replaces the web parts, the editor modules and the engine parts of the plugins that run with those of the plugins that the editor names, before its next run and without a reload of the page. The modules that run stop first, the last that started first, and their contexts let go of what they still hold. Then every module imports, from its address or from its bytes, and the modules start in the order of the list, the web module of each plugin with the same context that the plugins of a built site get and then its editor module with a context of the editor. The engine parts load last and serve the next app that runs, while the app that plays keeps its own. A list that is not well formed fails with `invalidRequest`, an engine part that the runtime cannot load fails with `unsupported`, and a module that does not import, does not start or does not load fails with `failed`, after the modules of the list that started stopped again, so either every module of the list runs or none does. A request that arrives while another one loads starts once that one ended, whatever its answer was, so the list of the newest request is the one that runs.
    async load(params) {
        const plugins = HaylenPlugins.readEditorList(params);
        const loaded = this.loading.then(() => this.replace(plugins));
        this.loading = loaded.catch(() => undefined);
        return Promise.race([loaded, this.ending]);
    }

    async replace(plugins) {
        this.checkRunning();
        await this.unload();
        this.checkRunning();
        await this.page.engine.loadPluginLibraries([]);

        try {
            const imports = plugins.flatMap((plugin) => HaylenPlugins.kEditorFields.filter((field) => plugin[field] !== undefined).map((field) => HaylenPlugins.importEditorModule(plugin, field)));
            const reads = plugins.filter((plugin) => plugin.engineModule !== undefined).map((plugin) => HaylenPlugins.readEngineModule(plugin));
            const [modules, libraries] = await Promise.all([Promise.all(imports), Promise.all(reads)]);
            await this.startModules(modules);
            if (libraries.length > 0) {
                await this.page.engine.loadPluginLibraries(libraries);
            }
        } catch (error) {
            await this.unload();
            throw HaylenEditor.failure(error.code || "failed", error.message);
        }

        return { plugins: plugins.map((plugin) => plugin.id) };
    }

    // Stops every module that started and closes its context, so its id takes a new context.
    async unload() {
        const started = [...this.started];
        await this.stop();
        for (const { context } of started) {
            context.close();
        }
    }

    // Reads the plugins of the request `plugins`: each one with its `id`, the `module` that holds its web module, the `editorModule` that holds its editor module and the `engineModule` that holds the side module of its engine part, at least one of them, each as an address or as its bytes, its `parameters` and the names of its methods that need the `userActivation` of the person.
    static readEditorList(params) {
        const plugins = params?.plugins;
        if (!Array.isArray(plugins)) {
            throw HaylenEditor.failure("invalidRequest", "The request \"plugins\" needs \"plugins\", a list of the plugins to run, which may be empty.");
        }

        const ids = new Set();
        for (const [index, plugin] of plugins.entries()) {
            const where = "Item " + (index + 1) + " of \"plugins\"";
            if (typeof plugin?.id !== "string" || !HaylenPlugins.kId.test(plugin.id)) {
                throw HaylenEditor.failure("invalidRequest", where + " needs an \"id\" of words of lowercase letters, digits and dashes joined by dots, such as \"camera-scanner\".");
            }

            if (ids.has(plugin.id)) {
                throw HaylenEditor.failure("invalidRequest", where + " names the plugin \"" + plugin.id + "\" a second time.");
            }

            const given = [...HaylenPlugins.kEditorFields, "engineModule"].filter((field) => plugin[field] !== undefined);
            if (given.length === 0) {
                throw HaylenEditor.failure("invalidRequest", where + " needs a \"module\" with the web module of \"" + plugin.id + "\", an \"editorModule\" with its editor module, an \"engineModule\" with its engine part or several of them.");
            }

            for (const field of given) {
                const module = plugin[field];
                if (typeof module !== "string" && !(module instanceof ArrayBuffer) && !ArrayBuffer.isView(module)) {
                    throw HaylenEditor.failure("invalidRequest", where + " needs its \"" + field + "\" as the address of the module as a string, or its bytes as an ArrayBuffer or a view of one.");
                }
            }

            ids.add(plugin.id);
        }

        return plugins;
    }

    // The fields of an item of the request `plugins` that hold an ES module, in the order their modules start.
    static kEditorFields = ["module", "editorModule"];

    // Imports the web module or the editor module of a plugin of the editor, by the field of the item that holds it, from its address, relative to the page, or from the bytes of its source, through an address of a blob that lives while the module imports.
    static async importEditorModule(plugin, field) {
        const module = plugin[field];
        const editor = field === "editorModule";
        if (typeof module === "string") {
            return { ...(await HaylenPlugins.importModule(plugin, module, document.baseURI, editor)), editor };
        }

        const source = URL.createObjectURL(new Blob([module], { type: "text/javascript" }));
        try {
            return { ...(await HaylenPlugins.importModule(plugin, source, document.baseURI, editor)), editor };
        } finally {
            URL.revokeObjectURL(source);
        }
    }

    // Reads the side module of the engine part of a plugin of the editor, from its address, relative to the page, or as a copy of its bytes, which stay with the caller.
    static async readEngineModule(plugin) {
        const { id, engineModule, parameters = {} } = plugin;
        if (typeof engineModule !== "string") {
            const bytes = engineModule instanceof ArrayBuffer ? new Uint8Array(engineModule) : new Uint8Array(engineModule.buffer, engineModule.byteOffset, engineModule.byteLength);
            return { id, module: bytes.slice(), parameters };
        }

        const address = new URL(engineModule, document.baseURI).href;
        const response = await fetch(address);
        if (!response.ok) {
            throw new Error("The engine part of the plugin \"" + id + "\" could not be downloaded from \"" + address + "\", and the server answered " + response.status + ".");
        }

        return { id, module: new Uint8Array(await response.arrayBuffer()), parameters };
    }

    // A plugin id: words of lowercase letters, digits and dashes that start with a letter, joined by dots.
    static kId = /^[a-z][a-z0-9-]*(\.[a-z][a-z0-9-]*)*$/;

    // Calls the optional `stop(context)` of every plugin that started, once and in the reverse order of their start, so a plugin lets go of what it holds, such as a camera, a socket or a worker, before the plugins it requires stop. Every `stop` begins at once, since a page that the browser unloads runs no later turn, and the result settles once the promises that they return settled. A `stop` that fails is logged and keeps no other plugin from stopping.
    stop() {
        const started = this.started.splice(0).reverse();
        const stops = started.map(({ id, instance, context }) => {
            try {
                return Promise.resolve(instance.stop?.(context)).catch((error) => this.stopFailed(id, error));
            } catch (error) {
                this.stopFailed(id, error);
                return Promise.resolve();
            }
        });
        return Promise.all(stops);
    }

    stopFailed(id, error) {
        const message = "The plugin \"" + id + "\" could not be stopped: " + (error.message || error);
        console.error(message);
        this.page.notify("onLog", "error", message);
    }

    // Imports a module of a plugin at an address relative to `address`, the web module or the editor module, which exports its class as its default export.
    static async importModule(plugin, path, address, editor = false) {
        const url = new URL(path, address).href;
        const subject = editor ? "The editor module of the plugin \"" + plugin.id + "\"" : "The plugin \"" + plugin.id + "\"";
        let module;
        try {
            module = await import(url);
        } catch (error) {
            throw new Error(subject + " could not be imported from \"" + url + "\": " + (error.message || error));
        }

        const PluginClass = module.default;
        if (typeof PluginClass !== "function" || typeof PluginClass.prototype?.start !== "function") {
            throw new Error(subject + " does not export its class with \"start(context)\" as the default export of \"" + url + "\". Write \"export default class\" with a \"start\" method.");
        }

        return { plugin, PluginClass };
    }

    ids() {
        return [...this.plugins.keys()];
    }

    // Native UI such as a full screen ad covers the app, which the engine then halts and mutes until the last cover ends.
    coverApp() {
        this.page.whenReady(() => this.page.callEngine("haylen_web_cover_app", [], []));
    }

    uncoverApp() {
        this.page.whenReady(() => this.page.callEngine("haylen_web_uncover_app", [], []));
    }

    // Adds a listener of an event of the engine by its name in Lua, such as `appErrorRaised`. The first listener of an event asks the engine for it and the last one that disconnects lets it go.
    listen(id, event, handler) {
        if (typeof event !== "string" || event === "") {
            throw new Error("The plugin \"" + id + "\" listens to an event without a name. Name an event of the engine, such as \"appErrorRaised\".");
        }

        const listener = { id, handler };
        let listeners = this.listeners.get(event);
        if (listeners === undefined) {
            listeners = new Set();
            this.listeners.set(event, listeners);
            this.page.whenReady(() => this.page.callEngine("haylen_web_add_listener", ["string"], [event]));
        }

        listeners.add(listener);
        return new HaylenConnection(() => {
            listeners.delete(listener);
            if (listeners.size === 0 && this.listeners.get(event) === listeners) {
                this.listeners.delete(event);
                this.page.whenReady(() => this.page.callEngine("haylen_web_remove_listener", ["string"], [event]));
            }
        });
    }

    // Hands an event of the engine to its listeners after the call of the engine returns, with its fields as one object. A listener that disconnected meanwhile hears nothing more, and one that fails is logged and keeps no other listener from hearing it.
    deliver(event, fields) {
        const listeners = this.listeners.get(event) || new Set();
        for (const listener of [...listeners]) {
            const { id, handler } = listener;
            queueMicrotask(() => {
                if (!listeners.has(listener)) {
                    return;
                }

                try {
                    handler(fields);
                } catch (error) {
                    const message = "The listener of the plugin \"" + id + "\" for the event \"" + event + "\" failed: " + (error.message || error);
                    console.error(message);
                    this.page.notify("onLog", "error", message);
                }
            });
        }
    }

    // Tells whether a method of the bridge needs the transient activation of the person, which its plugin names in `userActivation`.
    needsActivation(method) {
        const separator = method.lastIndexOf(".");
        const plugin = this.plugins.get(method.slice(0, separator));
        return plugin !== undefined && plugin.userActivation.includes(method.slice(separator + 1));
    }

    // Makes the context that the web module of a plugin receives in `start(context)`. The page makes one for every plugin of its list before the runtime starts, and an editor makes one for a module of its own.
    createContext(id, parameters, userActivation) {
        if (this.plugins.has(id)) {
            throw new Error("The plugin \"" + id + "\" already has a context.");
        }

        const plugin = { userActivation: userActivation || [] };
        this.plugins.set(id, plugin);
        this.postIds();
        return new HaylenPluginContext(this, id, parameters || {});
    }

    // Lets go of the id of a context that closed, so the engine no longer lists a web part of the plugin.
    release(id) {
        this.plugins.delete(id);
        this.postIds();
    }

    postIds() {
        if (this.page.worker !== null) {
            this.page.worker.setState({ nativePlugins: this.ids() });
        }
    }
}

// What the web module of a plugin receives in `start(context)`: the values of the parameters of the plugin and the methods that reach the app and the page. Methods, events, screens and streams take the id of the plugin in front of their names, as the Lua handle of the plugin expects.
class HaylenPluginContext {
    constructor(plugins, id, parameters) {
        this.plugins = plugins;
        this.page = plugins.page;
        this.id = id;
        this.parameters = parameters;
        this.restoredScreen = this.page.pluginScreens.takeRestored(id);
        // The class of the data views of Varn, which share memory of the heap with the app, so a plugin makes views with `VarnDataView.allocate` once the runtime started.
        this.VarnDataView = this.page.payloads.viewClass;
        // What the plugin added through the context and has not ended yet, which `close` ends.
        this.held = new HaylenHoldings();
        this.overlay = { add: (element, placement) => this.held.keep(this.page.overlays.add(id, element, placement), "remove") };
        this.views = { add: (name, factory) => this.held.keep(this.page.nativeViews.add(id, name, factory), "disconnect") };
        // The features of WebXR that the plugin needs, which every session asks the browser for, and the frames of the sessions, which the plugin reads what the engine does not track from, such as the estimate of the light or the depth.
        this.xr = {
            addFeatures: (names, options) => this.held.keep(this.page.xr.addFeatures(id, names, options), "disconnect"),
            on: (event, listener) => this.held.keep(this.page.xr.on(id, event, listener), "disconnect"),
        };
    }

    addHandler(method, handler) {
        return this.held.keep(this.page.bridge.addHandler(this.id + "." + method, handler), "disconnect");
    }

    addScreen(name, open) {
        return this.held.keep(this.page.pluginScreens.add(this.id + "." + name, open), "disconnect");
    }

    // Ends the handlers, screens, listeners, native views, overlay elements, covers and what the plugin added to WebXR that it still holds after its `stop`, and lets go of its id, as the request `plugins` of an editor does for the plugins of its previous run.
    close() {
        this.held.endAll();
        this.plugins.release(this.id);
    }

    emit(event, payload, options) {
        this.page.bridge.emit(this.id + "." + event, payload, options);
    }

    openLink(url) {
        this.page.bridge.openLink(url);
    }

    openVideoStream(name) {
        return this.page.streams.openVideo(this.id, name);
    }

    openAudioStream(name, options) {
        return this.page.streams.openAudio(this.id, name, options);
    }

    // Covers the app for native UI of the plugin that shows over it, such as a full screen ad, which halts and mutes the app until every cover ended. The cover ends with its `release` and with the plugin.
    coverApp() {
        this.plugins.coverApp();
        return this.held.keep(new HaylenCover(() => this.plugins.uncoverApp()), "release");
    }

    // Hears an event of the engine by its name in Lua, such as `appErrorRaised`, with the fields of the event as one object, until the connection that it returns disconnects.
    on(event, handler) {
        return this.held.keep(this.plugins.listen(this.id, event, handler), "disconnect");
    }

    require(needs) {
        return this.page.requirements.require(this.id, needs);
    }

    serviceWorker() {
        return this.page.serviceWorker.ready();
    }
}

// What the editor module of a plugin receives in `start(context)`: the values of the parameters of the plugin, the ways to add inspectors, property editors, gizmos, panels and commands to the editor of the page, which `Module.haylen.editor.extensions` lists, and the requests of the editor contract. Panels and commands take the id of the plugin in front of their names, as methods do.
class HaylenEditorContext {
    constructor(page, id, parameters) {
        this.page = page;
        this.id = id;
        this.parameters = parameters || {};
        // What the module added through the context and has not ended yet, which `close` ends.
        this.held = new HaylenHoldings();
    }

    // Adds what the editor shows in place of its own list of the properties of an object whose type is `type`, such as `Camera2D`, as the entries of the request `inspect` name it.
    addInspector(type, create) {
        return this.add({ kind: "inspector", type: HaylenEditorContext.readText(type, "type", "Camera2D"), create: HaylenEditorContext.readFunction(create, "create") });
    }

    // Adds what the editor shows to edit the property `property` of the objects whose type is `type`, such as the property `zoom` of `Camera2D`.
    addPropertyEditor(type, property, create) {
        const named = HaylenEditorContext.readText(type, "type", "Camera2D");
        return this.add({ kind: "propertyEditor", type: named, property: HaylenEditorContext.readText(property, "property", "zoom"), create: HaylenEditorContext.readFunction(create, "create") });
    }

    // Adds the handles that the editor draws over the view of the app for a selected object whose type is `type`.
    addGizmo(type, create) {
        return this.add({ kind: "gizmo", type: HaylenEditorContext.readText(type, "type", "Camera2D"), create: HaylenEditorContext.readFunction(create, "create") });
    }

    // Adds a panel of the editor named `<id>.<name>`, with the `title` of its options or its name as its title.
    addPanel(name, create, options = {}) {
        const named = this.id + "." + HaylenEditorContext.readText(name, "name", "palette");
        return this.add({ kind: "panel", name: named, title: options.title ?? named, create: HaylenEditorContext.readFunction(create, "create") });
    }

    // Adds a command of the editor named `<id>.<name>`, which the editor runs from its menus or its palette, with the `title` of its options or its name as its title.
    addCommand(name, run, options = {}) {
        const named = this.id + "." + HaylenEditorContext.readText(name, "name", "bake");
        return this.add({ kind: "command", name: named, title: options.title ?? named, run: HaylenEditorContext.readFunction(run, "run") });
    }

    // Sends a request of the editor contract, such as `inspect` or `console`. The requests `plugins` and `dispose` belong to the editor alone, since they end the module that sends them.
    request(method, params = {}) {
        if (method === "plugins" || method === "dispose") {
            return Promise.reject(HaylenEditor.failure("invalidRequest", "The editor module of the plugin \"" + this.id + "\" cannot send the request \"" + method + "\", which only the editor sends."));
        }

        return this.page.editor.request(method, params);
    }

    add(extension) {
        return this.held.keep(this.page.editorExtensions.add({ ...extension, plugin: this.id }), "disconnect");
    }

    // Ends what the module still holds after its `stop`, so the editor lists nothing of it.
    close() {
        this.held.endAll();
    }

    static readText(value, name, example) {
        if (typeof value !== "string" || value === "") {
            throw new Error("An editor module names its " + name + " as text, such as \"" + example + "\".");
        }

        return value;
    }

    static readFunction(value, name) {
        if (typeof value !== "function") {
            throw new Error("An editor module gives its \"" + name + "\" as a function.");
        }

        return value;
    }
}

// The inspectors, property editors, gizmos, panels and commands that the editor modules of plugins add, which the editor of the page reads through `Module.haylen.editor.extensions` with `list(kind)` and follows with `on("changed", listener)`.
class HaylenEditorExtensions {
    static kKinds = ["inspector", "propertyEditor", "gizmo", "panel", "command"];

    constructor(page) {
        this.page = page;
        this.entries = [];
        this.listeners = new Set();
    }

    // Adds an extension until the connection that it returns disconnects. A panel or a command takes a name that no other one of its kind holds.
    add(extension) {
        const named = extension.name !== undefined && this.entries.some((entry) => entry.kind === extension.kind && entry.name === extension.name);
        if (named) {
            throw new Error("The editor already has a " + extension.kind + " named \"" + extension.name + "\". Give each one a name of its own.");
        }

        const entry = Object.freeze({ ...extension });
        this.entries.push(entry);
        this.changed();
        return new HaylenConnection(() => {
            this.entries.splice(this.entries.indexOf(entry), 1);
            this.changed();
        });
    }

    // The extensions of one kind, in the order they were added.
    list(kind) {
        if (!HaylenEditorExtensions.kKinds.includes(kind)) {
            throw HaylenEditor.failure("invalidRequest", "The editor has no extensions of the kind \"" + kind + "\". Name one of " + HaylenEditorExtensions.kKinds.map((name) => "\"" + name + "\"").join(", ") + ".");
        }

        return this.entries.filter((entry) => entry.kind === kind);
    }

    // Hears every change of the extensions, once for each change, after the change ended, until the connection that it returns disconnects.
    on(event, listener) {
        if (event !== "changed" || typeof listener !== "function") {
            throw HaylenEditor.failure("invalidRequest", "The extensions of the editor tell only the event \"changed\", to a listener that is a function.");
        }

        this.listeners.add(listener);
        return new HaylenConnection(() => this.listeners.delete(listener));
    }

    // A listener that fails is logged and keeps no other listener from hearing the change.
    changed() {
        for (const listener of [...this.listeners]) {
            queueMicrotask(() => {
                try {
                    listener();
                } catch (error) {
                    const message = "A listener of the extensions of the editor failed: " + (error.message || error);
                    console.error(message);
                    this.page.notify("onLog", "error", message);
                }
            });
        }
    }
}

// What a context of a module added and has not ended yet: each registration keeps its own way to end, and `endAll` ends those that remain when the context closes.
class HaylenHoldings {
    constructor() {
        this.held = new Set();
        this.ended = false;
    }

    // Keeps a registration until it ends through its method `end` or until `endAll`, and returns it. One that a module adds after its context closed, such as at the end of a download, ends at once.
    keep(added, end) {
        const ending = added[end].bind(added);
        if (this.ended) {
            ending();
            return added;
        }

        const entry = () => ending();
        this.held.add(entry);
        added[end] = () => {
            this.held.delete(entry);
            ending();
        };
        return added;
    }

    endAll() {
        this.ended = true;
        const held = [...this.held];
        this.held.clear();
        for (const end of held) {
            end();
        }
    }
}

// The end of a registration that a plugin made, such as a handler or a screen, which `disconnect` ends once.
class HaylenConnection {
    constructor(end) {
        this.end = end;
    }

    disconnect() {
        const end = this.end;
        this.end = null;
        if (end !== null) {
            end();
        }
    }
}

// A cover of the app that a plugin made through `coverApp` of its context, which `release` ends once.
class HaylenCover {
    constructor(end) {
        this.end = end;
    }

    release() {
        const end = this.end;
        this.end = null;
        if (end !== null) {
            end();
        }
    }
}

// The files that open the site as an installed app, which the engine hands the app as `fileOpened`.
class HaylenOpenedFiles {
    constructor(page) {
        this.page = page;
    }

    // An installed web app that the browser opens with files of the types of its `file_handlers` receives them through the Launch Handler API, and the engine keeps a copy of each one in its file system and hands the app the copy as `fileOpened`, as the other platforms do.
    follow() {
        if (typeof window.launchQueue === "undefined") {
            return;
        }

        window.launchQueue.setConsumer((parameters) => {
            for (const handle of parameters.files) {
                this.open(handle).catch((error) => this.page.reportFailure("runtime", "lifecycle", "The file that opened the app could not be read: " + error.message));
            }
        });
    }

    async open(handle) {
        const file = await handle.getFile();
        const bytes = new Uint8Array(await file.arrayBuffer());
        this.page.whenReady(() => this.page.callEngine("haylen_web_open_file", ["string", "buffers"], [file.name, [bytes]]));
    }
}

// The files that the person drops on the canvas, which the engine hands the app together as `filesDropped`. The browser opens a file dropped on a page in the place of the page, so the page takes every file that no element of it takes for itself, such as the drop area of a plugin or of the site around the app, and refuses the ones that fall beside the canvas.
class HaylenDroppedFiles {
    constructor(page) {
        this.page = page;
    }

    follow() {
        this.page.listen(window, "dragover", (event) => this.cover(event));
        this.page.listen(window, "drop", (event) => this.take(event));
    }

    static holdsFiles(event) {
        return event.dataTransfer !== null && event.dataTransfer.types.includes("Files");
    }

    // The place of the pointer in framebuffer pixels of the engine, or nothing beside the canvas.
    findPoint(event) {
        const box = Module.canvas.getBoundingClientRect();
        const x = event.clientX - box.left;
        const y = event.clientY - box.top;
        if (x < 0 || y < 0 || x >= box.width || y >= box.height) {
            return null;
        }

        const scale = this.page.layout.drawableWidth / box.width;
        return { x: x * scale, y: y * scale };
    }

    // A drag of a link or a text over the canvas is refused too, which the browser would open in the place of the page.
    cover(event) {
        const files = HaylenDroppedFiles.holdsFiles(event);
        if (event.defaultPrevented || (!files && event.target !== Module.canvas)) {
            return;
        }

        event.preventDefault();
        event.dataTransfer.dropEffect = files && this.findPoint(event) !== null ? "copy" : "none";
    }

    take(event) {
        if (event.defaultPrevented || !HaylenDroppedFiles.holdsFiles(event)) {
            return;
        }

        event.preventDefault();
        const point = this.findPoint(event);
        if (point === null) {
            return;
        }

        // The browser empties the drop once the event ends, so the page takes its files at once.
        const files = [];
        for (const item of event.dataTransfer.items) {
            if (item.kind !== "file") {
                continue;
            }

            const entry = item.webkitGetAsEntry();
            if (entry !== null && entry.isDirectory) {
                console.warn("The app does not receive the folder \"" + entry.name + "\", since a page hands it only files. Drop the files of the folder instead.");
            } else {
                files.push(item.getAsFile());
            }
        }

        if (files.length > 0) {
            this.hand(files, point).catch((error) => this.page.reportFailure("runtime", "lifecycle", "The files dropped on the app could not be read: " + error.message));
        }
    }

    async hand(files, point) {
        const contents = await Promise.all(files.map(async (file) => new Uint8Array(await file.arrayBuffer())));
        const names = JSON.stringify(files.map((file) => file.name));
        this.page.whenReady(() => this.page.callEngine("haylen_web_drop_files", ["string", "buffers", "number", "number"], [names, contents, point.x, point.y]));
    }
}

// The one service worker of the site, which imports the scripts that plugins add to it for push messages, clicks on notifications, background sync and caches. The page registers it as it starts, and a web module reaches its registration through `context.serviceWorker()`, which settles once the worker is active.
class HaylenServiceWorker {
    constructor(page) {
        this.page = page;
        this.registration = null;
        this.failure = Object.assign(new Error("The site has no service worker, since no plugin of the app adds a script to it."), { code: "unsupported" });
    }

    // A page that cannot hold a service worker logs what it lacks once, and every call of `ready` fails with it.
    register(address) {
        const missing = this.page.requirements.findMissing("The service worker of the site", "serviceWorker", { secureContext: true, api: "navigator.serviceWorker" });
        if (missing) {
            this.failure = Object.assign(new Error(missing.message), { code: "unsupported", data: { missing: missing.missing } });
            return;
        }

        this.registration = navigator.serviceWorker.register(address).then(() => navigator.serviceWorker.ready);
        this.registration.catch((error) => {
            const message = "The service worker \"" + address + "\" of the site could not be registered: " + error.message;
            console.error(message);
            this.page.notify("onLog", "error", message);
        });
    }

    ready() {
        return this.registration ?? Promise.reject(this.failure);
    }
}

// The overlay layer lies over the canvas and lets the pointer through everywhere except on the elements of plugins, which it places by the anchors of their placements. An element with `reserve` set reserves the edge it sits on, in page pixels, and the engine widens the safe area of the app by it.
class HaylenOverlays {
    static kAnchors = {
        top: [0.5, 0],
        bottom: [0.5, 1],
        left: [0, 0.5],
        right: [1, 0.5],
        topLeft: [0, 0],
        topRight: [1, 0],
        bottomLeft: [0, 1],
        bottomRight: [1, 1],
        center: [0.5, 0.5],
    };

    constructor(page) {
        this.page = page;
        this.layer = null;
        this.resizes = null;
        this.items = new Set();
        this.serial = 0;
    }

    static readPlacement(placement) {
        const value = { anchor: "bottom", margin: 0, insideSafeArea: true, reserve: false, width: null, height: null, ...placement };
        if (!(value.anchor in HaylenOverlays.kAnchors)) {
            throw new Error("The overlay anchor \"" + value.anchor + "\" is unknown. It is one of \"" + Object.keys(HaylenOverlays.kAnchors).join("\", \"") + "\".");
        }

        return value;
    }

    // The safe area insets of the canvas box in page pixels, from the canvas pixels that the layout reports as far as the insets reach into the box.
    safeInsets(box) {
        const scale = box.width > 0 ? this.page.layout.drawableWidth / box.width : 1;
        const [left, top, right, bottom] = this.page.layout.safeAreaInsets().map((value) => value / scale);
        return { left, top, right, bottom };
    }

    // Tells the engine only what changed, and insets of `null` release the edge of the item.
    reserve(item, insets) {
        const previous = item.reserved;
        if (insets === previous || (insets && previous && ["left", "top", "right", "bottom"].every((edge) => insets[edge] === previous[edge]))) {
            return;
        }

        item.reserved = insets;
        const page = this.page;
        const key = item.key;
        if (insets) {
            page.whenReady(() => page.callEngine("haylen_web_reserve_insets", ["string", "number", "number", "number", "number"], [key, insets.left, insets.top, insets.right, insets.bottom]));
        } else {
            page.whenReady(() => page.callEngine("haylen_web_release_insets", ["string"], [key]));
        }
    }

    // The element keeps its own styles, apart from its position, and a size or a visibility that the placement sets over its own.
    place(item, box) {
        const element = item.element;
        const placement = item.placement;
        element.style.visibility = item.visible ? item.original.visibility : "hidden";
        element.style.width = placement.width === null ? item.original.width : placement.width + "px";
        element.style.height = placement.height === null ? item.original.height : placement.height + "px";

        if (!item.visible) {
            this.reserve(item, null);
            return;
        }

        const insets = placement.insideSafeArea ? this.safeInsets(box) : { left: 0, top: 0, right: 0, bottom: 0 };
        const width = element.offsetWidth;
        const height = element.offsetHeight;
        const [horizontal, vertical] = HaylenOverlays.kAnchors[placement.anchor];
        const margin = placement.margin;
        const areaWidth = box.width - insets.left - insets.right;
        const areaHeight = box.height - insets.top - insets.bottom;
        const x = insets.left + (horizontal === 0.5 ? (areaWidth - width) / 2 : horizontal === 0 ? margin : areaWidth - width - margin);
        const y = insets.top + (vertical === 0.5 ? (areaHeight - height) / 2 : vertical === 0 ? margin : areaHeight - height - margin);
        element.style.left = x + "px";
        element.style.top = y + "px";

        if (!placement.reserve || placement.anchor === "center") {
            this.reserve(item, null);
            return;
        }

        // The element reserves the edge its anchor names, from the edge of the canvas to its far side, in page pixels.
        const reserved = { left: 0, top: 0, right: 0, bottom: 0 };
        if (vertical === 0) {
            reserved.top = y + height;
        } else if (vertical === 1) {
            reserved.bottom = box.height - y;
        } else if (horizontal === 0) {
            reserved.left = x + width;
        } else {
            reserved.right = box.width - x;
        }

        this.reserve(item, reserved);
    }

    layout() {
        const layer = this.layer;
        if (!layer) {
            return;
        }

        const box = Module.canvas.getBoundingClientRect();
        HaylenPage.coverBox(layer, box);

        for (const item of this.items) {
            this.place(item, box);
        }
    }

    ensureLayer() {
        if (this.layer) {
            return this.layer;
        }

        const layer = document.createElement("div");
        layer.id = "haylen-overlay";
        layer.style.cssText = "position:fixed;left:0;top:0;width:0;height:0;overflow:hidden;pointer-events:none;z-index:2;";
        Module.canvas.after(layer);
        this.layer = layer;
        const layout = () => this.layout();
        this.resizes = this.page.observeSize(Module.canvas, layout);
        this.page.listen(window, "resize", layout);
        this.page.listen(window, "scroll", layout, { capture: true });

        if (window.visualViewport) {
            this.page.listen(window.visualViewport, "resize", layout);
        }

        return layer;
    }

    add(id, element, placement) {
        if (!(element instanceof HTMLElement)) {
            throw new Error("The plugin \"" + id + "\" can only place an HTML element over the app.");
        }

        const original = { width: element.style.width, height: element.style.height, visibility: element.style.visibility };
        const item = { key: id + "#" + ++this.serial, element, original, placement: HaylenOverlays.readPlacement(placement), visible: true, reserved: null };
        element.style.position = "absolute";
        element.style.pointerEvents = "auto";
        element.style.boxSizing = "border-box";
        this.ensureLayer().appendChild(element);
        this.items.add(item);
        this.resizes.observe(element);
        this.layout();
        return {
            update: (value) => {
                item.placement = HaylenOverlays.readPlacement(value);
                this.layout();
            },
            setVisible: (visible) => {
                item.visible = Boolean(visible);
                this.layout();
            },
            remove: () => this.remove(item),
        };
    }

    release() {
        this.layer?.remove();
        this.layer = null;
    }

    remove(item) {
        if (!this.items.delete(item)) {
            return;
        }

        this.resizes.unobserve(item.element);
        item.element.remove();
        this.reserve(item, null);
    }
}

// Reads the records of an update of the tree of accessible elements, in little-endian order: whether it replaces every element, the focus, the removed ids and each element that came or changed with its place, its texts and the text that a reader moves through.
class HaylenAccessibilityRecords {
    constructor(records) {
        this.records = records;
        this.view = new DataView(records.buffer, records.byteOffset, records.byteLength);
        this.decoder = new TextDecoder();
        this.offset = 0;
    }

    number(size) {
        const readers = { 1: () => this.view.getUint8(this.offset), 2: () => this.view.getUint16(this.offset, true), 4: () => this.view.getUint32(this.offset, true) };
        const value = readers[size]();
        this.offset += size;
        return value;
    }

    // An id takes all of its 64 bits, more than a number of JavaScript holds exactly, so it stays a `BigInt` on its way through the page and back to the engine.
    id() {
        const value = this.view.getBigUint64(this.offset, true);
        this.offset += 8;
        return value;
    }

    decimal() {
        const value = this.view.getFloat32(this.offset, true);
        this.offset += 4;
        return value;
    }

    text() {
        const length = this.number(4);
        const value = this.decoder.decode(this.records.subarray(this.offset, this.offset + length));
        this.offset += length;
        return value;
    }

    list(read) {
        const count = this.number(4);
        const values = [];
        for (let index = 0; index < count; ++index) {
            values.push(read());
        }

        return values;
    }

    readChanges() {
        const replaces = this.number(1) !== 0;
        const focused = this.id();
        const removed = this.list(() => this.id());
        const count = this.number(4);
        const elements = [];
        for (let index = 0; index < count; ++index) {
            elements.push(this.readElement());
        }

        return { replaces, focused, removed, elements };
    }

    readElement() {
        const id = this.id();
        const parent = this.id();
        const order = this.number(4);
        const bounds = [this.decimal(), this.decimal(), this.decimal(), this.decimal()];
        const offset = [this.decimal(), this.decimal()];
        const role = HaylenAccessibilityMirror.kRoleNames[this.number(1)];
        const live = HaylenAccessibilityMirror.kLive[this.number(1)];
        const clipsChildren = this.number(1) !== 0;
        const states = this.number(2);
        const actions = this.number(2);
        const nativeView = this.id();
        const roleDescription = this.text();
        const label = this.text();
        const value = this.text();
        const hint = this.text();
        const characterStarts = this.list(() => this.number(4));
        const wordStarts = this.list(() => this.number(4));
        const lineStarts = this.list(() => this.number(4));
        const selectionStart = this.number(4);
        const selectionEnd = this.number(4);
        const itemCount = this.number(4);
        const itemPlace = this.number(4);
        return { id, parent, order, bounds, offset, role, states, actions, live, clipsChildren, nativeView, roleDescription, label, value, hint, characterStarts, wordStarts, lineStarts, selectionStart, selectionEnd, itemCount, itemPlace };
    }
}

// The mirror of the UI for screen readers: a layer over the canvas that nothing shows, where every element of the UI is an element of the page with its ARIA role, name, value and states, nested in the element of its parent and placed where the app draws it, and two live regions that say the announcements of the app. Each update of the engine brings only the elements that changed, as records in little-endian order, and an element of the page follows its parent as it moves, since it lies in the content box of its parent, which the offset of the parent shifts and which cuts it where the parent clips its children. An element that shows a native view owns the wrapper of the view through `aria-owns`, so a reader reaches the elements of the view in the place of its node. A live element is a live region of the page whose text says its label and value. An element whose text a reader selects or replaces holds a text area of the page with that text and its selection, which screen readers move through by their own characters, words and lines. Activating, focusing, adjusting, selecting in or typing into an element of the mirror asks the engine for the same action through `haylen_web_accessibility_action`, and a focus that moves in the UI moves along in the mirror while the focus of the page is in it. The page holds one mirror over its canvas and one over the canvas of each output in the window of the output, whose host names that window, the canvas and the width of the canvas in the pixels of the engine.
class HaylenAccessibilityMirror {
    static kStates = { disabled: 1, checked: 2, selected: 4, focused: 8, expanded: 16, busy: 32 };
    static kActions = { focus: 1, activate: 2, increment: 4, decrement: 8, setSelection: 16, replaceText: 32, scrollForward: 256, scrollBackward: 512 };
    static kLive = [null, "polite", "assertive"];
    static kRoleNames = ["group", "text", "heading", "image", "button", "checkBox", "switch", "radioGroup", "radioButton", "tabList", "tab", "slider", "textField", "comboBox", "progressBar", "list", "menu", "menuItem", "scrollArea", "link", "dialog", "alert", "playArea"];
    static kRoles = {
        group: "group",
        text: null,
        heading: "heading",
        image: "img",
        button: "button",
        checkBox: "checkbox",
        switch: "switch",
        radioGroup: "radiogroup",
        radioButton: "radio",
        tabList: "tablist",
        tab: "tab",
        slider: "slider",
        textField: "textbox",
        comboBox: "combobox",
        progressBar: "progressbar",
        list: "list",
        menu: "menu",
        menuItem: "menuitem",
        scrollArea: "group",
        link: "link",
        dialog: "dialog",
        alert: "alert",
        playArea: "application",
    };
    // Clearing the region before the text makes screen readers say a text that repeats.
    static kAnnounceMilliseconds = 50;

    constructor(page, host) {
        this.page = page;
        this.host = host;
        this.layer = null;
        this.following = null;
        this.polite = null;
        this.assertive = null;
        this.nodes = new Map();
        this.scale = 0;
        this.focused = 0n;
        // The text that each live region is about to say.
        this.announcements = new Map();
    }

    act(id, action, selectionStart = 0, selectionEnd = 0, text = "") {
        this.page.callEngine("haylen_web_accessibility_action", ["bigint", "number", "number", "number", "string"], [id, action, selectionStart, selectionEnd, text]);
    }

    // The place in UTF-16 units of the value where a character starts, where the count of the characters is the end of the value.
    static toUnits(element, character) {
        return character < element.characterStarts.length ? element.characterStarts[character] : element.value.length;
    }

    // The character that holds a place in UTF-16 units of the value, where a place at or past the end is the count of the characters.
    static toCharacter(element, units) {
        const starts = element.characterStarts;
        if (units >= element.value.length) {
            return starts.length;
        }

        let low = 0;
        let high = starts.length;
        while (low < high) {
            const middle = (low + high) >> 1;
            if (starts[middle] <= units) {
                low = middle + 1;
            } else {
                high = middle;
            }
        }

        return Math.max(low - 1, 0);
    }

    createLayer() {
        const document = this.host.window.document;
        const canvas = this.host.canvas();
        const layer = document.createElement("div");
        layer.id = "haylen-accessibility";
        layer.style.cssText = "position:fixed;left:0;top:0;width:0;height:0;overflow:hidden;pointer-events:none;opacity:0;z-index:1;";
        for (const live of ["polite", "assertive"]) {
            const region = document.createElement("div");
            region.setAttribute("aria-live", live);
            region.setAttribute("aria-atomic", "true");
            region.style.cssText = "position:absolute;width:1px;height:1px;overflow:hidden;";
            layer.appendChild(region);
            this[live] = region;
        }

        canvas.after(layer);
        this.layer = layer;
        const place = () => this.place();
        // The window of an output closes long before the runtime ends, so the layer ends what follows its window itself.
        this.following = new AbortController();
        const { signal } = this.following;
        this.sizes = new this.host.window.ResizeObserver(place);
        this.sizes.observe(canvas);
        signal.addEventListener("abort", () => this.sizes.disconnect());
        this.host.window.addEventListener("resize", place, { signal });
        this.host.window.addEventListener("scroll", place, { capture: true, signal });
        return layer;
    }

    // The layer stays beside the canvas that takes the place of the one before.
    followCanvas() {
        if (this.layer !== null) {
            this.sizes.disconnect();
            this.sizes.observe(this.host.canvas());
            this.place();
        }
    }

    createNode(element) {
        const document = this.host.window.document;
        const node = document.createElement("div");
        node.style.cssText = "position:absolute;margin:0;padding:0;";
        node.addEventListener("click", (event) => this.clicked(node, event));
        node.addEventListener("focus", () => this.focusedNode(node));
        node.addEventListener("keydown", (event) => this.keyDown(node, event));
        // The content box has no role of its own, so the children of a list or a menu are its items in the tree of the screen reader.
        const content = document.createElement("div");
        content.setAttribute("role", "none");
        content.style.cssText = "position:absolute;width:0;height:0;margin:0;padding:0;";
        node.appendChild(content);
        node.haylenId = element.id;
        node.haylenContent = content;
        node.haylenElement = null;
        node.haylenField = null;
        return node;
    }

    // The text area of an element whose text a reader selects or replaces, which tells the engine the selection and the text that the reader gives it.
    createField(node) {
        const field = this.host.window.document.createElement("textarea");
        field.style.cssText = "position:absolute;left:0;top:0;width:100%;height:100%;margin:0;padding:0;border:0;resize:none;";
        field.addEventListener("focus", () => this.focusedNode(node));
        field.addEventListener("select", () => this.selected(node));
        field.addEventListener("selectionchange", () => this.selected(node));
        field.addEventListener("input", () => this.typed(node));
        node.insertBefore(field, node.haylenContent);
        node.haylenField = field;
        return field;
    }

    selected(node) {
        const element = node.haylenElement;
        const field = node.haylenField;
        const start = HaylenAccessibilityMirror.toCharacter(element, field.selectionStart);
        const end = HaylenAccessibilityMirror.toCharacter(element, field.selectionEnd);
        if (element.actions & HaylenAccessibilityMirror.kActions.setSelection && (start !== element.selectionStart || end !== element.selectionEnd)) {
            this.act(element.id, HaylenAccessibilityMirror.kActions.setSelection, start, end);
        }
    }

    typed(node) {
        const element = node.haylenElement;
        if (element.actions & HaylenAccessibilityMirror.kActions.replaceText) {
            this.act(element.id, HaylenAccessibilityMirror.kActions.replaceText, 0, element.characterStarts.length, node.haylenField.value);
        }
    }

    // The click of a reader goes to the innermost element that it activates, such as a button inside a card that a press opens.
    clicked(node, event) {
        if (node.haylenActions & HaylenAccessibilityMirror.kActions.activate) {
            event.stopPropagation();
            this.act(node.haylenId, HaylenAccessibilityMirror.kActions.activate);
        }
    }

    focusedNode(node) {
        if (node.haylenActions & HaylenAccessibilityMirror.kActions.focus && node.haylenId !== this.focused) {
            this.act(node.haylenId, HaylenAccessibilityMirror.kActions.focus);
        }
    }

    // A space that the person types into the text area of a field is part of its text.
    keyDown(node, event) {
        if (event.key === " " && event.target === node.haylenField && !node.haylenField.readOnly) {
            event.stopPropagation();
            return;
        }

        const actions = HaylenAccessibilityMirror.kActions;
        const page = { PageDown: actions.scrollForward, PageUp: actions.scrollBackward }[event.key];
        if (page !== undefined && node.haylenField === null) {
            // The innermost area whose content goes on that way takes the page, so an area at its end hands the key to the one around it.
            if (node.haylenActions & page) {
                this.act(node.haylenId, page);
                event.preventDefault();
                event.stopPropagation();
            }

            return;
        }

        const up = event.key === "ArrowUp" || event.key === "ArrowRight";
        const down = event.key === "ArrowDown" || event.key === "ArrowLeft";
        if ((up && node.haylenActions & actions.increment) || (down && node.haylenActions & actions.decrement)) {
            this.act(node.haylenId, up ? actions.increment : actions.decrement);
            event.preventDefault();
            event.stopPropagation();
        } else if ((event.key === "Enter" || event.key === " ") && node.haylenActions & actions.activate) {
            this.act(node.haylenId, actions.activate);
            event.preventDefault();
            event.stopPropagation();
        }
    }

    static setAttribute(node, name, value) {
        if (value === null || value === undefined || value === "") {
            node.removeAttribute(name);
        } else if (node.getAttribute(name) !== String(value)) {
            node.setAttribute(name, String(value));
        }
    }

    // The roles of ARIA for the roles of the engine, where a text is plain text of the page, a text field holds its text and a live element says its label and value as the text of its region. The name of a role of an app or a plugin is the description of the role of ARIA, which only an element with a role takes.
    describe(node, element) {
        const states = HaylenAccessibilityMirror.kStates;
        const set = HaylenAccessibilityMirror.setAttribute;
        const editable = element.characterStarts.length > 0 && (element.actions & (HaylenAccessibilityMirror.kActions.setSelection | HaylenAccessibilityMirror.kActions.replaceText)) !== 0;
        // A list of ARIA holds items of a list, which alone tell their place, so an item that a press activates stays a button without one.
        const item = element.itemPlace !== 0 && element.role === "group";
        const counted = element.itemCount !== 0 && element.role === "scrollArea";
        const role = editable ? null : item ? "listitem" : counted ? "list" : HaylenAccessibilityMirror.kRoles[element.role];
        set(node, "role", role);
        node.haylenActions = element.actions;
        const named = role !== null;
        const live = element.live !== null;
        set(node, "aria-live", element.live);
        set(node, "aria-atomic", live ? "true" : null);
        set(node, "aria-label", named && !live ? element.label : null);
        // The value of a combo box that is no field of the page is the text that it holds.
        const holdsValue = element.role === "textField" || element.role === "comboBox";
        let text = named ? (holdsValue ? element.value : "") : element.label;
        if (live) {
            text = [element.label, element.value].filter((part) => part !== "").join(", ");
        } else if (editable) {
            text = "";
        }

        if (node.firstChild === null || node.firstChild.nodeType !== Node.TEXT_NODE) {
            node.insertBefore(this.host.window.document.createTextNode(text), node.firstChild);
        } else if (node.firstChild.data !== text) {
            node.firstChild.data = text;
        }

        set(node, "aria-level", element.role === "heading" ? 2 : null);
        set(node, "aria-valuetext", element.role === "slider" || element.role === "progressBar" ? element.value : null);
        set(node, "aria-description", element.hint);
        set(node, "aria-roledescription", named ? element.roleDescription : null);
        const checkable = element.role === "checkBox" || element.role === "switch" || element.role === "radioButton";
        set(node, "aria-checked", checkable ? String((element.states & states.checked) !== 0) : null);
        set(node, "aria-selected", element.role === "tab" ? String((element.states & states.selected) !== 0) : null);
        set(node, "aria-pressed", element.role === "button" && element.states & states.selected ? "true" : null);
        set(node, "aria-expanded", element.states & states.expanded ? "true" : null);
        set(node, "aria-disabled", element.states & states.disabled ? "true" : null);
        set(node, "aria-busy", element.states & states.busy ? "true" : null);
        set(node, "tabindex", element.actions & HaylenAccessibilityMirror.kActions.focus && !editable ? -1 : null);
        set(node, "aria-owns", element.nativeView !== 0n ? HaylenNativeViews.wrapperId(element.nativeView) : null);
        if (editable) {
            this.describeField(node, element);
        } else if (node.haylenField !== null) {
            node.haylenField.remove();
            node.haylenField = null;
        }
    }

    // Tells the place of an item among all the items of its list, also those that the page holds no element of, for the roles that ARIA gives a place.
    static placeItem(node, count) {
        const element = node.haylenElement;
        const placed = element.itemPlace !== 0 && count !== 0 && (element.role === "group" || element.role === "menuItem");
        HaylenAccessibilityMirror.setAttribute(node, "aria-posinset", placed ? element.itemPlace : null);
        HaylenAccessibilityMirror.setAttribute(node, "aria-setsize", placed ? count : null);
    }

    // The items of a list follow its count, and an item that comes or moves takes the count of the list around it.
    placeItems(element) {
        if (element.itemPlace !== 0) {
            HaylenAccessibilityMirror.placeItem(this.nodes.get(element.id), this.nodes.get(element.parent)?.haylenElement.itemCount ?? 0);
        }

        if (element.itemCount !== 0) {
            for (const child of this.nodes.get(element.id).haylenContent.children) {
                HaylenAccessibilityMirror.placeItem(child, element.itemCount);
            }
        }
    }

    // The text area holds the value and the selection of the element, and takes no text where the element takes none.
    describeField(node, element) {
        const set = HaylenAccessibilityMirror.setAttribute;
        const field = node.haylenField ?? this.createField(node);
        set(field, "aria-label", element.label);
        set(field, "aria-description", element.hint);
        set(field, "aria-roledescription", element.roleDescription);
        set(field, "aria-disabled", element.states & HaylenAccessibilityMirror.kStates.disabled ? "true" : null);
        field.readOnly = (element.actions & HaylenAccessibilityMirror.kActions.replaceText) === 0;
        field.rows = Math.max(element.lineStarts.length, 1);
        if (field.value !== element.value) {
            field.value = element.value;
        }

        const start = HaylenAccessibilityMirror.toUnits(element, element.selectionStart);
        const end = HaylenAccessibilityMirror.toUnits(element, element.selectionEnd);
        if (field.selectionStart !== start || field.selectionEnd !== end) {
            field.setSelectionRange(start, end);
        }
    }

    // A focus that moves in the UI reaches the text area of an element that holds one.
    static focusTarget(node) {
        return node.haylenField ?? node;
    }

    // Places an element in CSS pixels inside the content box of its parent, from its bounds in canvas pixels, and shifts its own content box by its offset.
    static position(node, scale) {
        const element = node.haylenElement;
        node.style.left = element.bounds[0] * scale + "px";
        node.style.top = element.bounds[1] * scale + "px";
        node.style.width = element.bounds[2] * scale + "px";
        node.style.height = element.bounds[3] * scale + "px";
        node.style.overflow = element.clipsChildren ? "hidden" : "visible";
        node.haylenContent.style.left = -element.offset[0] * scale + "px";
        node.haylenContent.style.top = -element.offset[1] * scale + "px";
    }

    // Compares two elements of the page among the children of their parent, by their order and then by their id.
    static compare(node, other) {
        const element = node.haylenElement;
        const sibling = other.haylenElement;
        if (element.order !== sibling.order) {
            return element.order - sibling.order;
        }

        return element.id < sibling.id ? -1 : 1;
    }

    // The positions of a longest run of growing ranks among the positions given in their order, found by patience sorting.
    static growing(positions, ranks) {
        const tails = [];
        const previous = new Array(positions.length);
        for (let place = 0; place < positions.length; ++place) {
            const rank = ranks[positions[place]];
            let low = 0;
            let high = tails.length;
            while (low < high) {
                const middle = (low + high) >> 1;
                if (ranks[positions[tails[middle]]] < rank) {
                    low = middle + 1;
                } else {
                    high = middle;
                }
            }

            previous[place] = low > 0 ? tails[low - 1] : -1;
            tails[low] = place;
        }

        const run = [];
        for (let place = tails.length > 0 ? tails[tails.length - 1] : -1; place >= 0; place = previous[place]) {
            run.push(positions[place]);
        }

        return run;
    }

    // The positions of the children that keep their places: a longest run of children that already lie in their order, which always holds the child with the focus of the page.
    static staying(ranks, focused) {
        const all = Array.from(ranks.keys());
        if (focused < 0) {
            return HaylenAccessibilityMirror.growing(all, ranks);
        }

        const before = all.filter((position) => position < focused && ranks[position] < ranks[focused]);
        const after = all.filter((position) => position > focused && ranks[position] > ranks[focused]);
        const run = HaylenAccessibilityMirror.growing(before, ranks);
        run.push(focused);
        return run.concat(HaylenAccessibilityMirror.growing(after, ranks));
    }

    // Moves an element of the page before another child of its holder, or to its end, through `moveBefore` where the browser has it, which keeps the focus and the state of what moves, and an element that joins from outside the page, such as one that just came, joins through `insertBefore`.
    static move(holder, node, next) {
        if (typeof holder.moveBefore === "function" && holder.isConnected && node.isConnected) {
            holder.moveBefore(node, next);
        } else {
            holder.insertBefore(node, next);
        }
    }

    // Puts the children of a parent in their order with the elements that join it and moves only the children that must move, so the child with the focus of the page stays where it is and the browser keeps the focus without the mirror giving it again. The children of the root lie in the layer past its live regions, and the children of an element in its content box, where a child that leaves for another parent stays until that parent takes it.
    arrange(parentId, joining) {
        const holder = parentId === 0n ? this.layer : this.nodes.get(parentId).haylenContent;
        const children = [];
        for (let child = holder.firstChild; child !== null; child = child.nextSibling) {
            if (child.haylenElement !== undefined && child.haylenElement.parent === parentId) {
                children.push(child);
            }
        }

        const ordered = children.concat(joining).sort(HaylenAccessibilityMirror.compare);
        const ranks = new Map(ordered.map((node, rank) => [node, rank]));
        const active = this.host.window.document.activeElement;
        const focused = children.findIndex((child) => child.contains(active));
        const staying = HaylenAccessibilityMirror.staying(children.map((child) => ranks.get(child)), focused);
        const kept = new Set(staying.map((position) => children[position]));
        let next = null;
        for (let rank = ordered.length - 1; rank >= 0; --rank) {
            const node = ordered[rank];
            if (!kept.has(node)) {
                HaylenAccessibilityMirror.move(holder, node, next);
            }

            next = node;
        }
    }

    // Covers the canvas with the layer and places every element again when the size of a canvas pixel in CSS pixels changed.
    place() {
        const layer = this.layer;
        if (!layer) {
            return;
        }

        const box = this.host.canvas().getBoundingClientRect();
        HaylenPage.coverBox(layer, box);
        const drawableWidth = this.host.drawableWidth();
        const scale = drawableWidth > 0 ? box.width / drawableWidth : 1;
        if (scale === this.scale) {
            return;
        }

        this.scale = scale;
        for (const node of this.nodes.values()) {
            HaylenAccessibilityMirror.position(node, scale);
        }
    }

    // Takes the changes of an update: the removed branches go first, since an update may remove an element and give it again, and the elements that came or moved join their parents once every changed element exists, since an update may give a parent after its children.
    update(records) {
        const changes = new HaylenAccessibilityRecords(records).readChanges();
        const layer = this.layer || this.createLayer();
        if (changes.replaces) {
            for (const node of this.nodes.values()) {
                node.remove();
            }

            this.nodes.clear();
        }

        for (const id of changes.removed) {
            this.nodes.get(id).remove();
            this.nodes.delete(id);
        }

        this.place();
        // The parents whose children came, left for another parent or changed their order, each with the elements that join it.
        const arranging = new Map();
        for (const element of changes.elements) {
            let node = this.nodes.get(element.id);
            if (!node) {
                node = this.createNode(element);
                this.nodes.set(element.id, node);
            }

            const previous = node.haylenElement;
            const joins = previous === null || previous.parent !== element.parent;
            if (joins || previous.order !== element.order) {
                const joining = arranging.get(element.parent) ?? [];
                if (joins) {
                    joining.push(node);
                }

                arranging.set(element.parent, joining);
            }

            node.haylenElement = element;
            this.describe(node, element);
            HaylenAccessibilityMirror.position(node, this.scale);
        }

        for (const [parentId, joining] of arranging) {
            this.arrange(parentId, joining);
        }

        for (const element of changes.elements) {
            this.placeItems(element);
        }

        if (changes.focused !== this.focused) {
            this.focused = changes.focused;
            const node = this.nodes.get(changes.focused);
            if (node && layer.contains(this.host.window.document.activeElement)) {
                HaylenAccessibilityMirror.focusTarget(node).focus({ preventScroll: true });
            }
        }
    }

    // Takes the elements off the page, once the worker that held them ended.
    release() {
        this.following?.abort();
        this.layer?.remove();
        this.layer = null;
        this.nodes.clear();
        this.scale = 0;
        this.focused = 0n;
    }

    // Texts that come together are said together, while a text that interrupts takes the place of the one before it.
    announce(text, interrupt) {
        if (!this.layer) {
            this.createLayer();
        }

        const region = interrupt ? this.assertive : this.polite;
        const waiting = this.announcements.get(region);
        this.announcements.set(region, interrupt || waiting === undefined ? text : waiting + "\n" + text);
        if (waiting !== undefined) {
            return;
        }

        region.textContent = "";
        setTimeout(() => {
            region.textContent = this.announcements.get(region);
            this.announcements.delete(region);
        }, HaylenAccessibilityMirror.kAnnounceMilliseconds);
    }
}

// The streams of the web parts of plugins by the key the page gives each, which the engine side opens once the runtime is ready and answers through `streamOpened` with the room of an audio stream, logging why the engine refused a stream.
class HaylenPageStreams {
    constructor(page) {
        this.page = page;
        this.open = new Map();
        this.nextKey = 1;
    }

    // Starts a stream, or returns the one that is open with the same arguments, whose memory its pushes share. A stream that the engine refused opens again, so its reason reaches the log again.
    start(kind, args) {
        for (const stream of this.open.values()) {
            if (stream.kind === kind && !stream.refused && stream.args.every((value, index) => value === args[index])) {
                return stream;
            }
        }

        const stream = { key: this.nextKey++, kind, args, opened: false, refused: false, room: 0, sent: 0 };
        this.open.set(stream.key, stream);
        this.page.whenReady(() => this.page.engine.openStream(stream.key, kind, args));
        return stream;
    }

    // The size of what a video stream copies, from the natural size of each kind of source.
    static sourceSize(source) {
        if (typeof VideoFrame !== "undefined" && source instanceof VideoFrame) {
            return [source.displayWidth, source.displayHeight];
        }

        if (source instanceof HTMLVideoElement) {
            return [source.videoWidth, source.videoHeight];
        }

        if (source instanceof HTMLImageElement) {
            return [source.naturalWidth, source.naturalHeight];
        }

        return [source.width, source.height];
    }

    // The timestamp in seconds of a `VideoFrame`, of the current frame of a video, or of the moment of the push.
    static sourceTime(source) {
        if (typeof VideoFrame !== "undefined" && source instanceof VideoFrame && source.timestamp !== null) {
            return source.timestamp / 1e6;
        }

        return source instanceof HTMLVideoElement ? source.currentTime : performance.now() / 1000;
    }

    opened(key, opened, room) {
        const stream = this.open.get(key);
        stream.opened = opened;
        stream.refused = !opened;
        stream.room = room;
    }

    // In the Worker mode the worker reports the room of each audio stream after each push and while the stream plays, with the frames that it received until then, so the frames still on their way to it take their share of that room.
    roomChanged(key, room, received) {
        const stream = this.open.get(key);
        stream.room = room - (stream.sent - received);
    }

    // A video stream hands each source to the engine side, which draws it into a canvas of its size and hands the RGBA pixels to the engine, which keeps the newest frame for its texture. In the Worker mode the page transfers the source to the worker as a `VideoFrame`, so the page never reads its pixels. Pushes before the stream opened, and of a video without its first frame yet, are dropped and return `false`.
    openVideo(id, name) {
        const stream = this.start("video", [id, name]);
        return { push: (source, timestamp) => this.pushVideo(stream, source, timestamp) };
    }

    pushVideo(stream, source, timestamp) {
        const [width, height] = HaylenPageStreams.sourceSize(source);

        if (!stream.opened || !(width > 0 && height > 0)) {
            return false;
        }

        return this.page.engine.pushVideo(stream.key, source, width, height, timestamp === undefined ? HaylenPageStreams.sourceTime(source) : timestamp);
    }

    // An audio stream hands interleaved `Float32Array` samples to the ring of the engine, and `push` returns how many frames fit. The capacity defaults to one second of frames.
    openAudio(id, name, options) {
        const { sampleRate, channels, capacity } = { capacity: options.sampleRate, ...options };
        const stream = this.start("audio", [id, name, sampleRate, channels, capacity]);
        return { push: (samples) => this.pushAudio(stream, samples, channels) };
    }

    pushAudio(stream, samples, channels) {
        if (samples.length % channels !== 0) {
            throw new Error("Audio samples come in whole frames, one sample for every channel.");
        }

        if (!stream.opened) {
            return 0;
        }

        return this.page.engine.pushAudio(stream, samples, channels);
    }
}

// The size of the canvas as the engine sees it: the width in pixels of the drawable that the engine draws into, which turns framebuffer pixels into page pixels over the canvas box, the safe area and the fold. The canvas takes every pixel of the screen, while the pixel density cap of the app may keep the drawable narrower. The safe area and the fold change only with the layout of the page, so the engine, which asks for them in every frame, reads them once after each change of the size, the scroll, the orientation or the posture of the page. A phone turned from one landscape to the other keeps its size while its cutout moves to the other side.
class HaylenPageLayout {
    constructor(page) {
        this.page = page;
        this.drawableWidth = 0;
        this.safeArea = null;
        this.foldBounds = undefined;
        this.reportedPixels = null;
    }

    follow() {
        const forget = () => this.forget();
        this.followPixels();
        this.page.listen(window, "resize", forget);
        this.page.listen(window, "scroll", forget, { passive: true });

        if (screen.orientation) {
            this.page.listen(screen.orientation, "change", forget);
        }
        if (navigator.devicePosture) {
            this.page.listen(navigator.devicePosture, "change", forget);
        }
    }

    release() {
        document.getElementById("haylen-safe-area")?.remove();
        this.forget();
    }

    forget() {
        this.safeArea = null;
        this.foldBounds = undefined;
    }

    setDrawableWidth(width) {
        this.drawableWidth = width;
        this.forget();
    }

    // Only the browser knows on which pixels of the screen the box of the canvas starts and ends, which it tells an observer of the pixels of a box, and Safari tells none.
    followPixels() {
        if (typeof ResizeObserverEntry === "undefined" || !("devicePixelContentBoxSize" in ResizeObserverEntry.prototype)) {
            return;
        }

        const report = (entries) => {
            const [size] = entries.at(-1).devicePixelContentBoxSize;
            this.reportedPixels = [size.inlineSize, size.blockSize];
        };
        this.page.observeSize(Module.canvas, report, { box: "device-pixel-content-box" });
    }

    // The pixels of the screen under the box of a canvas, whose box may hold a part of a CSS pixel, such as the 411.43 of a phone of 1080 pixels at the density 2.625.
    static pixelsOf(opened, canvas) {
        const box = canvas.getBoundingClientRect();
        return [Math.round(box.width * opened.devicePixelRatio), Math.round(box.height * opened.devicePixelRatio)];
    }

    // The pixels that the browser reported count while they are those of the box within a pixel, since the report comes after the box changed, and the emulation of a device in the developer tools reports the pixels of the real screen.
    canvasPixels() {
        const pixels = HaylenPageLayout.pixelsOf(window, Module.canvas);
        const reported = this.reportedPixels;
        const agrees = reported !== null && pixels.every((count, side) => Math.abs(count - reported[side]) <= 1);
        return [...(agrees ? reported : pixels), window.devicePixelRatio || 1];
    }

    // Turns framebuffer pixels of the engine into page pixels over the canvas box.
    toPage(bounds) {
        const box = Module.canvas.getBoundingClientRect();
        const scale = box.width / this.drawableWidth;
        return { left: box.left + bounds[0] * scale, top: box.top + bounds[1] * scale, width: bounds[2] * scale, height: bounds[3] * scale };
    }

    // Reads `env(safe-area-inset-*)` of the viewport through a hidden probe and returns the part of each inset that covers the canvas, in framebuffer pixels, so a canvas away from the edges that a cutout or the bars of the system cover has none.
    safeAreaInsets() {
        if (this.safeArea) {
            return this.safeArea;
        }

        let probe = document.getElementById("haylen-safe-area");
        if (!probe) {
            probe = document.createElement("div");
            probe.id = "haylen-safe-area";
            probe.style.cssText = "position:fixed;visibility:hidden;pointer-events:none;padding:env(safe-area-inset-top) env(safe-area-inset-right) env(safe-area-inset-bottom) env(safe-area-inset-left);";
            document.body.appendChild(probe);
        }

        const style = getComputedStyle(probe);
        const box = Module.canvas.getBoundingClientRect();
        const scale = box.width > 0 ? this.drawableWidth / box.width : 0;
        const covered = [
            parseFloat(style.paddingLeft) - box.left,
            parseFloat(style.paddingTop) - box.top,
            parseFloat(style.paddingRight) - (window.innerWidth - box.right),
            parseFloat(style.paddingBottom) - (window.innerHeight - box.bottom),
        ];
        this.safeArea = covered.map((inset) => Math.max(0, inset || 0) * scale);
        return this.safeArea;
    }

    // Reads the segments of the viewport, which a browser on a foldable or dual-screen device splits at the fold, and the posture of the device, and returns the fold across the canvas in framebuffer pixels as `[left, top, right, bottom, vertical, halfOpened, separating, occluding]`, or `null` while the viewport has one segment.
    fold() {
        if (this.foldBounds === undefined) {
            this.foldBounds = this.readFold();
        }

        return this.foldBounds;
    }

    readFold() {
        const segments = window.viewport && window.viewport.segments;
        if (!segments || segments.length < 2) {
            return null;
        }

        const [first, second] = segments;
        const vertical = second.left >= first.right;
        const box = Module.canvas.getBoundingClientRect();
        const scale = box.width > 0 ? this.drawableWidth / box.width : 0;
        const gap = vertical ? [first.right, box.top, second.left, box.bottom] : [box.left, first.bottom, box.right, second.top];
        const bounds = [(gap[0] - box.left) * scale, (gap[1] - box.top) * scale, (gap[2] - box.left) * scale, (gap[3] - box.top) * scale];
        const folded = navigator.devicePosture !== undefined && navigator.devicePosture.type === "folded";
        const occluding = vertical ? gap[2] > gap[0] : gap[3] > gap[1];
        return [...bounds, vertical ? 1 : 0, folded ? 1 : 0, 1, occluding ? 1 : 0];
    }
}

// The screens of the page: the one it shows on until the person lets the page see every screen through the Window Management API, whose screens then report their changes. Until then `screen.isExtended` tells whether the device has more screens, which the page reports as unlisted. Each screen gets an id the first time the page sees it, which it keeps while it stays connected, and its points are the CSS pixels of the screens around it.
class HaylenScreens {
    constructor(page) {
        this.page = page;
        this.details = null;
        this.ids = new WeakMap();
        this.counted = 0;
    }

    idOf(shown) {
        if (!this.ids.has(shown)) {
            this.counted += 1;
            this.ids.set(shown, "screen-" + this.counted);
        }

        return this.ids.get(shown);
    }

    // The screen that the page holds the details of by its id, once the person let the page see every screen.
    find(display) {
        return this.details !== null ? this.details.screens.find((shown) => this.idOf(shown) === display) : undefined;
    }

    describeScreen(shown) {
        const detailed = this.details !== null;
        return {
            id: this.idOf(shown),
            name: detailed ? shown.label : "",
            bounds: detailed ? [shown.left, shown.top, shown.width, shown.height] : [0, 0, shown.width, shown.height],
            workArea: detailed ? [shown.availLeft, shown.availTop, shown.availWidth, shown.availHeight] : [0, 0, shown.availWidth, shown.availHeight],
            scale: detailed ? shown.devicePixelRatio : window.devicePixelRatio,
            primary: detailed ? shown.isPrimary : true,
        };
    }

    describe() {
        const all = this.details !== null ? this.details.screens : [window.screen];
        const current = this.details !== null ? this.details.currentScreen : window.screen;
        const unlisted = this.details === null && window.screen.isExtended === true;
        return JSON.stringify({ current: this.idOf(current), displays: all.map((shown) => this.describeScreen(shown)), unlisted });
    }

    changed() {
        if (this.page.worker !== null) {
            this.page.worker.setState({ displays: this.describe() });
        }

        this.page.whenReady(() => this.page.callEngine("haylen_web_displays_changed", [], []));
    }

    // Asks to see every screen, and once the page sees them follows their changes, which `requestEvery` does for the app.
    async seeEvery() {
        const details = await window.getScreenDetails();
        if (this.details !== null) {
            return;
        }

        // The screen of the page keeps its id as the browser describes it in detail, so the app sees the others join it rather than a new screen.
        this.ids.set(details.currentScreen, this.idOf(window.screen));
        this.details = details;
        const changed = () => this.changed();
        this.page.listen(details, "screenschange", changed);
        this.page.listen(details, "currentscreenchange", changed);
        this.changed();
    }

    follow() {
        if (window.screen.addEventListener) {
            this.page.listen(window.screen, "change", () => this.changed());
        }

        this.followPermission().catch((error) => console.warn("The browser did not tell whether the page may see every screen: " + error.message));
    }

    // A page that already holds the permission, which the person gave on an earlier visit or in the settings of the site, sees every screen without asking again, from the start and from the moment the permission changes to granted.
    async followPermission() {
        if (typeof window.getScreenDetails !== "function") {
            return;
        }

        const status = await navigator.permissions.query({ name: "window-management" });
        this.page.listen(status, "change", () => this.permissionChanged(status));
        this.permissionChanged(status);
    }

    permissionChanged(status) {
        if (status.state === "granted") {
            this.seeEvery().catch((error) => console.warn("The page holds the permission to see every screen, but the browser did not describe them: " + error.message));
        }
    }

    // The browser lists every screen through the Window Management API once the person allows it, which it asks for only shortly after a click or a key of the person.
    requestEvery(id) {
        this.page.gated.settle(id, async () => {
            const missing = this.page.requirements.findMissing("Every screen", "screens", { secureContext: true, permissionsPolicy: "window-management" });
            if (missing) {
                return { state: "unsupported", message: missing.message, missing: missing.missing };
            }

            if (typeof window.getScreenDetails !== "function") {
                return { state: "unsupported", message: "The browser cannot list every screen, since it lacks the Window Management API." };
            }

            try {
                await this.seeEvery();
                return { state: "granted" };
            } catch (error) {
                if (error.name === "NotAllowedError") {
                    return { state: "denied", message: "The person has not allowed the page to see every screen, which the settings of the site in the browser allow again." };
                }

                return { state: "unsupported", message: "The browser cannot list every screen: " + error.message };
            }
        });
    }
}

// The outputs of the app on other screens, each a window of the browser that `window.open` places on its screen through the Window Management API, with a canvas that fills the window and that the WebGPU device presents into. A browser opens such a window only shortly after a click or a key of the person, so the app opens an output from a button, and a window that the browser blocks ends the output with the reason. The window covers the work area of its screen when the output asks for fullscreen, since a page cannot make another window fullscreen without a gesture inside it. The endings are those of `platform::Output::Ending`, in its order.
class HaylenOutputs {
    static kEndings = { person: 1, disconnected: 2, unsupported: 3 };
    static kPointer = ["number", "number", "number", "number", "number", "number", "number"];

    constructor(page) {
        this.page = page;
        this.open = new Map();
    }

    end(number, ending, reason) {
        this.close(number);
        this.page.whenReady(() => this.page.callEngine("haylen_web_output_ended", ["number", "number", "string"], [number, ending, reason]));
    }

    canvasOf(number) {
        return this.open.get(number)?.canvas ?? null;
    }

    // The window of an output that is open, with its canvas and the width of its canvas in the pixels of the engine, or null.
    findWindow(number) {
        const output = this.open.get(number);
        if (output === undefined) {
            return null;
        }

        return { window: output.window, canvas: output.canvas, drawableWidth: () => HaylenOutputs.pixelsOf(output.window, output.canvas)[0] };
    }

    openOutput(number, display, title, fullscreen, width, height) {
        const target = this.page.screens.find(display);
        if (target === undefined) {
            queueMicrotask(() => this.end(number, HaylenOutputs.kEndings.disconnected, ""));
            return;
        }

        const size = fullscreen ? [target.availWidth, target.availHeight] : [Math.min(width, target.availWidth), Math.min(height, target.availHeight)];
        const left = target.availLeft + Math.round((target.availWidth - size[0]) / 2);
        const top = target.availTop + Math.round((target.availHeight - size[1]) / 2);
        // Every output opens a window of its own, so a window that an earlier output or the popup blocker of the browser left open never stands in for it.
        const opened = window.open("", "_blank", `popup,left=${left},top=${top},width=${size[0]},height=${size[1]}`);
        if (opened === null) {
            queueMicrotask(() => this.end(number, HaylenOutputs.kEndings.unsupported, "The browser blocked the window of the output. A browser opens a window only shortly after a click or a key of the person, so open the output from a button."));
            return;
        }

        // A window that the page cannot fill ends the output with the reason of the browser, which the log of the engine shows, instead of staying empty.
        try {
            this.fill(number, opened, title);
        } catch (error) {
            opened.close();
            queueMicrotask(() => this.end(number, HaylenOutputs.kEndings.unsupported, "The window of the output could not be prepared: " + error.message));
        }
    }

    // Lays a canvas over the whole window of an output, which the WebGPU device presents into, follows its size and hands the engine its pointer.
    fill(number, opened, title) {
        const document = opened.document;
        document.title = title;
        document.body.style.cssText = "margin:0;overflow:hidden;background:#000";
        const canvas = document.createElement("canvas");
        canvas.style.cssText = "display:block;width:100vw;height:100vh;touch-action:none";
        document.body.appendChild(canvas);
        // Screen readers read the GUIs on the output in its window, through a mirror of their elements over its canvas.
        const accessibility = new HaylenAccessibilityMirror(this.page, { window: opened, canvas: () => canvas, drawableWidth: () => HaylenOutputs.pixelsOf(opened, canvas)[0] });
        const output = { window: opened, canvas, accessibility };
        this.open.set(number, output);

        // In the Worker mode the worker draws into the canvas of the output, which the page hands it before it reports its size.
        if (this.page.worker !== null) {
            const offscreen = canvas.transferControlToOffscreen();
            this.page.worker.post({ type: "output", number, canvas: offscreen }, [offscreen]);
        }

        for (const type of ["pointerdown", "pointermove", "pointerup"]) {
            canvas.addEventListener(type, (event) => this.sendPointer(number, canvas, event));
        }

        canvas.addEventListener("wheel", (event) => this.sendWheel(number, event), { passive: false });
        opened.addEventListener("resize", () => this.reportSize(number, output));
        opened.addEventListener("pagehide", () => this.windowHidden(number, output));
        this.reportSize(number, output);
    }

    // The canvas of an output in the pixels of the engine, which the target of the output covers.
    static pixelsOf(opened, canvas) {
        return HaylenPageLayout.pixelsOf(opened, canvas).map((count) => Math.max(1, count));
    }

    reportSize(number, output) {
        const pixels = HaylenOutputs.pixelsOf(output.window, output.canvas);
        this.page.whenReady(() => this.page.callEngine("haylen_web_output_canvas", ["number", "number", "number", "number"], [number, pixels[0], pixels[1], output.window.devicePixelRatio]));
    }

    // The engine hands the elements of an output only once the output has its canvas, and the elements of an output that closed go with it.
    updateAccessibility(number, records) {
        this.open.get(number)?.accessibility.update(records);
    }

    // The canvas captures the pointer while a button is down, so a press that ends outside the window ends for the engine too.
    sendPointer(number, canvas, event) {
        if (event.type === "pointerdown") {
            canvas.setPointerCapture(event.pointerId);
        }

        for (const change of HaylenPageInput.readMouse(event)) {
            const values = [number, change, event.offsetX, event.offsetY, event.button, 0, 0];
            this.page.whenReady(() => this.page.callEngine("haylen_web_output_pointer", HaylenOutputs.kPointer, values));
        }
    }

    sendWheel(number, event) {
        event.preventDefault();
        const values = [number, 3, event.offsetX, event.offsetY, 0, -event.deltaX / 100, -event.deltaY / 100];
        this.page.whenReady(() => this.page.callEngine("haylen_web_output_pointer", HaylenOutputs.kPointer, values));
    }

    windowHidden(number, output) {
        if (this.open.get(number) === output) {
            this.end(number, HaylenOutputs.kEndings.person, "");
        }
    }

    close(number) {
        const output = this.open.get(number);
        if (output !== undefined) {
            this.open.delete(number);
            this.page.nativeViews.closeWindow(number);
            output.window.close();
        }
    }

    closeAll() {
        for (const number of [...this.open.keys()]) {
            this.close(number);
        }
    }
}

// The forms of the page. Each form of the UI is a hidden `<form>` that holds a hidden input for each field of the form on screen, with its value and its `autocomplete`, while the element of the field that edits joins the form through its `form` attribute, so the autofill of the browser and its password manager see the whole form. A value that the browser fills into a hidden input reaches the engine as `TextAutofilled`. A form that the person sent leaves with its values, which tells the password manager that it went through, and a form that leaves unsent leaves empty, so the browser offers to keep nothing.
class HaylenForms {
    constructor(page) {
        this.page = page;
        // The forms by their id, each with its element and its inputs by the id of their field.
        this.forms = new Map();
    }

    static getElementId(form) {
        return "haylen-form-" + form;
    }

    // Shows the forms of the fields on screen, except the field that edits, whose element joins its form instead of a hidden input.
    show(fields, edited, active, elements) {
        const listed = new Set();
        for (const field of fields) {
            if (field.form === 0 || (edited && edited.id === field.id)) {
                continue;
            }

            this.place(field);
            listed.add(field.id);
        }

        for (const [id, form] of this.forms) {
            for (const [field, input] of form.inputs) {
                if (!listed.has(field)) {
                    input.value = "";
                    input.remove();
                    form.inputs.delete(field);
                }
            }

            if (form.inputs.size === 0 && (!edited || edited.form !== id)) {
                form.element.remove();
                this.forms.delete(id);
            }
        }

        for (const element of elements) {
            if (element === active && edited && edited.form !== 0) {
                this.getForm(edited.form);
                element.setAttribute("form", HaylenForms.getElementId(edited.form));
            } else {
                element.removeAttribute("form");
            }
        }
    }

    getForm(id) {
        let form = this.forms.get(id);
        if (form) {
            return form;
        }

        const element = document.createElement("form");
        element.id = HaylenForms.getElementId(id);
        element.hidden = true;
        element.addEventListener("submit", (event) => event.preventDefault());
        Module.canvas.after(element);
        form = { element, inputs: new Map() };
        this.forms.set(id, form);
        return form;
    }

    place(field) {
        const form = this.getForm(field.form);
        const type = field.password ? "password" : "text";
        let input = form.inputs.get(field.id);
        if (input && input.type !== type) {
            input.value = "";
            input.remove();
            input = undefined;
        }

        if (!input) {
            input = document.createElement("input");
            input.type = type;
            input.hidden = true;
            input.addEventListener("input", () => this.report(field.id, input));
            form.element.append(input);
            form.inputs.set(field.id, input);
        }

        input.setAttribute("autocomplete", field.autocomplete);
        if (input.value !== field.text) {
            input.value = field.text;
        }
    }

    report(field, input) {
        this.page.callEngine("haylen_web_text_autofilled", ["number", "string"], [field, input.value]);
    }

    // Sends a form, whose fields are those on screen with the element of the field that edits. A browser with the Credential Management API keeps the account of a form with a password through it, and any other browser reads the submission of the form.
    submit(id, fields, edited, active) {
        const form = this.forms.get(id);
        if (!form) {
            return;
        }

        const credential = HaylenForms.readCredential(fields.filter((field) => field.form === id), edited, active);
        if (credential && window.PasswordCredential && navigator.credentials) {
            navigator.credentials.store(new PasswordCredential(credential)).catch((error) => console.warn("The browser did not keep the account of the form: " + error.message));
        } else {
            form.element.requestSubmit();
        }

        form.element.remove();
        this.forms.delete(id);
    }

    // The account of a form: its user name, or its email when it has none, and its new password, or its password when it has none.
    static readCredential(fields, edited, active) {
        const values = new Map();
        for (const field of fields) {
            values.set(field.autocomplete, edited && edited.id === field.id ? active.value : field.text);
        }

        const name = values.get("username") || values.get("email");
        const password = values.get("new-password") || values.get("current-password");
        return name && password ? { id: name, password } : null;
    }
}

// Native text editing. A hidden textarea, or a password input, lies over the focused field next to the canvas, so phones open their keyboard and browsers bring their input methods, paste and copy, while the UI keeps the history of the field. The engine also lists the fields on screen, because Safari on iOS opens the keyboard only when an element takes the focus inside a user gesture. A tap on a field hands its element to that field at once, in `tapped`, and the element keeps what the person types there until the engine edits the field, with the keys that move the caret or erase past what it holds.
class HaylenTextFields {
    // The keys that act on the text around the caret, by the way that each one goes through it.
    static kCaretKeys = { ArrowLeft: { way: -1 }, ArrowRight: { way: 1 }, Backspace: { way: -1, erases: true }, Delete: { way: 1, erases: true } };
    static kKeyboardGlideMilliseconds = 250;

    constructor(page) {
        this.page = page;
        this.elements = {};
        this.field = null;
        this.fields = [];
        this.tapSlop = 0;
        this.active = null;
        this.tapped = null;
        this.composition = null;

        // The selection of the active element that the engine knows, as the page reported it or wrote it last.
        this.known = { start: 0, end: 0 };
        this.finishing = false;
        this.keyboard = [0, 0, 0, 0];
        this.keyboardHeight = 0;
        this.keyboardGlide = { from: 0, to: 0, start: 0, running: false };
        this.forms = new HaylenForms(page);
        // The presses on the canvas by pointer, with where each one started and whether another pointer pressed meanwhile.
        this.presses = new Map();
    }

    // The engine counts code points, while JavaScript strings count characters outside the Basic Multilingual Plane twice.
    static toCodePoints(value, index) {
        let count = 0;
        for (let position = 0; position < index; count++) {
            const code = value.charCodeAt(position);
            position += code >= 0xd800 && code <= 0xdbff && position + 1 < value.length ? 2 : 1;
        }

        return count;
    }

    static toUtf16(value, codePoints) {
        let position = 0;
        for (let count = 0; count < codePoints && position < value.length; count++) {
            const code = value.charCodeAt(position);
            position += code >= 0xd800 && code <= 0xdbff && position + 1 < value.length ? 2 : 1;
        }

        return position;
    }

    static isInside(place, x, y) {
        return x >= place.left && x <= place.left + place.width && y >= place.top && y <= place.top + place.height;
    }

    isElement(target) {
        return Object.values(this.elements).includes(target);
    }

    // The kind of element that edits a field: a password input, an input for a single line with a content type, whose autofill browsers offer on inputs alone, or a textarea.
    static kindOf(field) {
        if (field.password) {
            return "password";
        }

        return field.multiline || field.autocomplete === "off" ? "textarea" : "line";
    }

    // The limit of a field counts code points, as on every platform, so the page cuts the text itself instead of with `maxlength`, which counts UTF-16 units. What the person typed or pasted ends at the caret, so the cut takes its end and leaves the text around it. A composition is cut once it ends.
    limit(target, field) {
        const value = target.value;
        const excess = HaylenTextFields.toCodePoints(value, value.length) - field.maxLength;
        if (field.maxLength <= 0 || this.composition || excess <= 0) {
            return;
        }

        const end = target.selectionEnd;
        const caret = HaylenTextFields.toUtf16(value, Math.max(0, HaylenTextFields.toCodePoints(value, end) - excess));
        target.value = value.slice(0, caret) + value.slice(end);
        target.setSelectionRange(caret, caret);
    }

    // Reports what an element holds to the field that it edits, which an element that a tap handed to a field the engine does not edit yet has none of.
    report(target) {
        const field = this.field;
        if (!field || target !== this.active || (this.tapped && this.tapped.target === target)) {
            return;
        }

        this.limit(target, field);
        const value = target.value;
        const composition = this.composition;
        const toCodePoints = HaylenTextFields.toCodePoints;
        const start = composition ? toCodePoints(value, composition.start) : -1;
        const end = composition ? toCodePoints(value, Math.min(value.length, composition.start + composition.length)) : -1;
        this.known = { start: target.selectionStart, end: target.selectionEnd };
        const values = [field.id, field.revision, value, toCodePoints(value, target.selectionStart), toCodePoints(value, target.selectionEnd), start, end];
        this.page.callEngine("haylen_web_text_edited", ["number", "number", "string", "number", "number", "number", "number"], values);
    }

    // The browser moves the caret with the key and tells of it only in a later task, so a frame of the engine may come in between. The move then reaches the engine before the text of the engine takes its place, on the revision that the person saw, and no key gets lost.
    reportUntoldMove(target) {
        if (target === this.active && (target.selectionStart !== this.known.start || target.selectionEnd !== this.known.end)) {
            this.report(target);
        }
    }

    // Actions are 0 for submit, 1 for next, 2 for cancel, 3 for a keyboard the user closed, and, while the field chooses in the list at its caret, 4 and 5 for the arrows that move up and down in it and 6 for the return and tab keys that accept the chosen choice. Tab with Shift is 23, for the field before, and `readHistoryStep` reads the undo and the redo. A field whose UI moves the caret between the rows sends the moves of `readRowMove`.
    static readAction(event, field) {
        if (event.type !== "keydown" || event.isComposing || event.keyCode === 229) {
            return -1;
        }

        const plain = !event.shiftKey && !event.ctrlKey && !event.altKey && !event.metaKey;
        if (field.choosing && plain && (event.key === "ArrowUp" || event.key === "ArrowDown")) {
            return event.key === "ArrowUp" ? 4 : 5;
        }

        if (field.choosing && plain && (event.key === "Enter" || event.key === "Tab")) {
            return 6;
        }

        if (event.key === "Enter" && !field.multiline) {
            return 0;
        }

        if (event.key === "Tab") {
            return event.shiftKey ? 23 : 1;
        }

        if (event.key === "Escape") {
            return 2;
        }

        const step = HaylenTextFields.readHistoryStep(event);
        if (step >= 0) {
            return step;
        }

        return field.rowMoves ? HaylenTextFields.readRowMove(event) : -1;
    }

    // The UI keeps the one history of a field, so the page takes the keys of undo, 24, and redo, 25, before the browser steps through its own: Z with Command on Apple systems and with Control elsewhere, with Shift for redo, and Y with Control elsewhere.
    static readHistoryStep(event) {
        const apple = HaylenTextFields.runsOnApple();
        const primary = apple ? event.metaKey && !event.ctrlKey : event.ctrlKey && !event.metaKey;
        if (!primary || event.altKey) {
            return -1;
        }

        const key = HaylenTextFields.readKey(event);
        if (key === "z") {
            return event.shiftKey ? 25 : 24;
        }

        return key === "y" && !apple && !event.shiftKey ? 25 : -1;
    }

    // The menus of the browser and the gestures of a phone undo and redo without a key, which the element hears before its text changes.
    stepHistory(event) {
        const undo = event.inputType === "historyUndo";
        const steps = undo || event.inputType === "historyRedo";
        if (!steps || !this.field || this.field.id === 0) {
            return;
        }

        event.preventDefault();
        if (!this.tapped) {
            this.report(event.target);
            this.act(undo ? 24 : 25);
        }
    }

    // The browser tells no script which command it gives a key, so the page reads the keys that move by the rows and the pages of a text by the system that the browser runs on. The numbers are 7 and 8 for the row above and below, 9 and 10 for the left and the right end of the row, 11 and 12 for its start and its end, 13 and 14 for a page up and down, and 8 more for each while Shift extends the selection. Home, End and the page keys scroll on Apple systems and move nothing there.
    static readRowMove(event) {
        const apple = HaylenTextFields.runsOnApple();
        const plain = !event.ctrlKey && !event.altKey && !event.metaKey;
        const command = event.metaKey && !event.ctrlKey && !event.altKey;
        const control = event.ctrlKey && !event.metaKey && !event.altKey;
        const option = event.altKey && !event.ctrlKey && !event.metaKey;
        const moves = apple
            ? [
                  [plain, { ArrowUp: 7, ArrowDown: 8 }],
                  [control, { p: 7, n: 8 }],
                  [command, { ArrowLeft: 9, ArrowRight: 10 }],
                  [option, { PageUp: 13, PageDown: 14 }],
              ]
            : [[plain, { ArrowUp: 7, ArrowDown: 8, Home: 11, End: 12, PageUp: 13, PageDown: 14 }]];
        const keys = moves.find(([held]) => held);
        const move = keys?.[1][HaylenTextFields.readKey(event)];
        if (move === undefined) {
            return -1;
        }

        return event.shiftKey ? move + 8 : move;
    }

    // A layout without Latin letters, such as a Cyrillic one, moves by the letter that a Latin keyboard has at the place of the key.
    static readKey(event) {
        if (event.key.length !== 1) {
            return event.key;
        }

        const letter = event.key.toLowerCase();
        return /^\p{Script=Latin}$/u.test(letter) || !event.code.startsWith("Key") ? letter : event.code.slice(3).toLowerCase();
    }

    static runsOnApple() {
        const system = navigator.userAgentData?.platform || navigator.platform;
        return /^(mac|iphone|ipad|ipod)/i.test(system);
    }

    act(action) {
        if (this.field) {
            this.page.callEngine("haylen_web_text_action", ["number", "number"], [this.field.id, action]);
        }
    }

    // The browser tells where the keyboard stops, without the steps of its animation. So the page glides the height that it reports from where the keyboard was to where it stops, and the UI moves with the glide.
    reportKeyboard() {
        const height = this.measureKeyboard();
        const glide = this.keyboardGlide;
        if (height === glide.to) {
            return;
        }

        glide.from = this.keyboardHeight;
        glide.to = height;
        glide.start = performance.now();
        if (!glide.running) {
            glide.running = true;
            requestAnimationFrame((time) => this.glideKeyboard(time));
        }
    }

    glideKeyboard(time) {
        const glide = this.keyboardGlide;
        const progress = Math.min(1, Math.max(0, (time - glide.start) / HaylenTextFields.kKeyboardGlideMilliseconds));
        const eased = 1 - (1 - progress) ** 3;
        this.sendKeyboard(glide.from + (glide.to - glide.from) * eased);
        glide.running = progress < 1;
        if (glide.running) {
            requestAnimationFrame((next) => this.glideKeyboard(next));
        }
    }

    // The height of the part of the canvas that the keyboard covers, in framebuffer pixels.
    measureKeyboard() {
        if (!this.field || !Module.canvas) {
            return 0;
        }

        const box = Module.canvas.getBoundingClientRect();
        const covered = box.bottom - Math.max(box.top, this.findKeyboardTop());
        return box.width > 0 && covered >= 1 ? (covered * this.page.layout.drawableWidth) / box.width : 0;
    }

    // The top of the keyboard in the coordinates of the window. A browser with the virtual keyboard API lays the keyboard over the page and tells its rectangle as the keyboard starts to move, and another browser shrinks the visible viewport above the keyboard once it moved.
    findKeyboardTop() {
        const keyboard = navigator.virtualKeyboard;
        if (keyboard && keyboard.overlaysContent) {
            const rect = keyboard.boundingRect;
            return rect.height > 0 ? rect.top : Infinity;
        }

        const viewport = window.visualViewport;
        return viewport ? viewport.offsetTop + viewport.height : Infinity;
    }

    // The keyboard frame covers the bottom of the canvas up to the height, in framebuffer pixels, and a hidden keyboard covers nothing.
    sendKeyboard(height) {
        this.keyboardHeight = height;
        let frame = [0, 0, 0, 0];
        const drawableWidth = this.page.layout.drawableWidth;
        const box = Module.canvas ? Module.canvas.getBoundingClientRect() : null;
        if (box && box.width > 0 && height >= 1) {
            const canvasHeight = (box.height * drawableWidth) / box.width;
            frame = [0, canvasHeight - height, drawableWidth, height];
        }

        if (frame.some((value, index) => value !== this.keyboard[index])) {
            this.keyboard = frame;
            this.page.callEngine("haylen_web_keyboard", ["number", "number", "number", "number"], frame);
        }
    }

    element(kind) {
        if (this.elements[kind]) {
            return this.elements[kind];
        }

        const target = document.createElement(kind === "textarea" ? "textarea" : "input");
        if (kind === "password") {
            target.type = "password";
        }

        // A font of 16 pixels keeps Safari on iOS from zooming into the page when the element takes the focus.
        target.style.cssText = "position:fixed;left:0;top:0;width:1px;height:1px;opacity:0;color:transparent;caret-color:transparent;background:transparent;border:0;margin:0;padding:0;outline:none;resize:none;overflow:hidden;font-size:16px;pointer-events:none;z-index:1;";
        target.addEventListener("beforeinput", (event) => this.stepHistory(event));
        target.addEventListener("input", () => {
            if (this.tapped?.target === target) {
                this.tapped.wrote = true;
            }

            this.report(target);
        });
        target.addEventListener("selectionchange", () => this.report(target));
        target.addEventListener("compositionstart", () => {
            this.composition = { start: target.selectionStart, length: 0 };
        });
        target.addEventListener("compositionupdate", (event) => {
            if (this.composition) {
                this.composition.length = event.data.length;
            }
        });
        target.addEventListener("compositionend", () => {
            this.composition = null;
            this.report(target);
        });

        for (const type of ["paste", "copy", "cut"]) {
            target.addEventListener(type, (event) => event.stopPropagation());
        }

        Module.canvas.after(target);
        this.elements[kind] = target;
        return target;
    }

    // Chooses the keyboard and places the element.
    configure(target, field) {
        target.setAttribute("inputmode", field.inputMode);
        if (field.enterKeyHint) {
            target.setAttribute("enterkeyhint", field.enterKeyHint);
        } else {
            target.removeAttribute("enterkeyhint");
        }

        target.setAttribute("autocapitalize", field.autocapitalize);
        target.setAttribute("autocomplete", field.autocomplete);
        target.setAttribute("autocorrect", field.autocorrect ? "on" : "off");
        target.spellcheck = field.autocorrect;
        this.place(target, field);
    }

    // The element lies over the field, so the input methods of a desktop open their candidate windows next to it. A phone or a tablet scrolls its page to show the caret of the element that has the focus, while the engine itself lifts the field over the keyboard, so on a phone or a tablet the element lies at the top left of the visible viewport, as large as the field within it, where the browser has nothing to show and never scrolls.
    place(target, field) {
        const place = this.page.layout.toPage(field.bounds);
        const viewport = window.visualViewport;
        if (viewport && this.page.screenOrientation.handheld.matches) {
            place.left = viewport.offsetLeft;
            place.top = viewport.offsetTop;
            place.width = Math.min(place.width, viewport.width);
            place.height = Math.min(place.height, viewport.height);
        }

        target.style.left = place.left + "px";
        target.style.top = place.top + "px";
        target.style.width = Math.max(place.width, 1) + "px";
        target.style.height = Math.max(place.height, 1) + "px";
    }

    // The visible viewport changed, so the keyboard covers another part of the canvas and the element of the field that edits follows the viewport.
    followViewport() {
        if (this.active && this.field) {
            this.place(this.active, this.field);
        }

        this.reportKeyboard();
    }

    // Takes the focus from an element without the blur counting as a keyboard that the person closed.
    blurQuietly(target) {
        this.finishing = true;
        target.blur();
        this.finishing = false;
    }

    blurActive() {
        if (this.active && document.activeElement === this.active) {
            this.blurQuietly(this.active);
        }
    }

    // A phone or a tablet opens its keyboard for the element that takes the focus, and a finger edits a field only once it taps it. So outside a tap the element takes the focus on a phone or a tablet only while the keyboard is already open for an element of a field, as when a key moves the editing to the next field, while a field that the app focuses on its own edits without the keyboard until the person taps it, even right after a tap on something else. The turn screen of the page covers the app, so no element of a field takes the focus under it.
    mayFocus(keyboardOpen) {
        const orientation = this.page.screenOrientation;
        if (orientation.turnShown) {
            return false;
        }

        return keyboardOpen || !orientation.handheld.matches;
    }

    // The turn screen takes the focus from the element of the field that edits, so the keyboard closes under it, while the field goes on editing until the person taps it again.
    cover() {
        this.blurActive();
    }

    // The element that a tap handed over holds only what the person typed since, so a key at the edge of it acts on the text of the field, which comes with the editing. Such a key waits in its order with what was typed before it, and the browser takes every other one.
    keepCaretKey(event, tapped) {
        const key = HaylenTextFields.kCaretKeys[event.key];
        const { selectionStart, selectionEnd, value } = tapped.target;
        const edge = key?.way === 1 ? value.length : 0;
        if (event.type !== "keydown" || event.isComposing || event.ctrlKey || event.altKey || event.metaKey || key === undefined || selectionStart !== edge || selectionEnd !== edge) {
            return;
        }

        event.preventDefault();
        tapped.keys.push({ typed: value, wrote: tapped.wrote, key, extends: event.shiftKey && !key.erases });
        tapped.wrote = false;
        tapped.target.value = "";
    }

    // The text and the selection of a field once the person typed into it.
    static type(state, typed) {
        const caret = state.start + typed.length;
        return { text: state.text.slice(0, state.start) + typed + state.text.slice(state.end), start: caret, end: caret, backward: false };
    }

    // The text and the selection of a field after a key of `kCaretKeys`, which goes by one character as the person sees it, such as an emoji of several code points.
    static pressCaretKey(state, { key, extends: extending }) {
        const { text, start, end, backward } = state;
        if (start !== end && !extending) {
            const caret = key.way < 0 ? start : end;
            return key.erases ? HaylenTextFields.type(state, "") : { text, start: caret, end: caret, backward: false };
        }

        const caret = backward ? start : end;
        const inside = key.way < 0 ? caret - 1 : caret;
        const character = new Intl.Segmenter(undefined, { granularity: "grapheme" }).segment(text).containing(inside);
        const next = character === undefined ? caret : key.way < 0 ? character.index : character.index + character.segment.length;
        if (key.erases) {
            return HaylenTextFields.type({ text, start: Math.min(caret, next), end: Math.max(caret, next) }, "");
        }

        const anchor = !extending ? next : backward ? end : start;
        return { text, start: Math.min(anchor, next), end: Math.max(anchor, next), backward: next < anchor };
    }

    // Starts editing a field, or follows it. The text and the selection change only with a new revision, so an open composition survives. What the person typed into the element since a tap handed it to the field goes in place of the selection of the field, with its composition, and reaches the engine with the revision of the editing, and so does an action of a key typed meanwhile.
    edit(field) {
        const target = this.element(HaylenTextFields.kindOf(field));
        this.reportUntoldMove(target);
        const keyboardOpen = this.isElement(document.activeElement);
        if (this.active !== target) {
            this.blurActive();
        }

        this.configure(target, field);
        const tapped = this.tapped;
        this.tapped = null;
        const handed = tapped && tapped.target === target;
        const kept = handed && tapped.field.id === field.id;
        const pending = kept ? { keys: tapped.keys, wrote: tapped.wrote, typed: target.value } : { keys: [], wrote: false, typed: "" };
        const replaced = handed || !this.field || this.field.id !== field.id || this.field.revision !== field.revision || this.active !== target;
        this.active = target;
        this.field = field;
        if (replaced) {
            this.replace(target, field, pending);
        }

        this.showForms();

        if (document.activeElement !== target && this.mayFocus(keyboardOpen)) {
            target.focus({ preventScroll: true });
        }

        this.reportKeyboard();
        if (pending.wrote || pending.keys.length > 0) {
            this.report(target);
        }

        if (kept && tapped.action !== undefined) {
            this.act(tapped.action);
        }
    }

    // The element takes the text of the field with its selection, and only what the person typed goes in place of the text that the selection holds, after the keys that waited for it. Text that the person typed and erased again took that place too.
    replace(target, field, { keys, wrote, typed }) {
        let state = { text: field.text, start: HaylenTextFields.toUtf16(field.text, field.selectionStart), end: HaylenTextFields.toUtf16(field.text, field.selectionEnd), backward: field.selectionBackward };
        for (const pressed of keys) {
            state = HaylenTextFields.pressCaretKey(pressed.wrote ? HaylenTextFields.type(state, pressed.typed) : state, pressed);
        }

        const { start } = state;
        if (wrote) {
            state = HaylenTextFields.type(state, typed);
        }

        if (target.value !== state.text) {
            target.value = state.text;
        }

        if (typed && this.composition) {
            this.composition.start += start;
        } else {
            this.composition = null;
        }

        target.setSelectionRange(state.start, state.end, state.backward ? "backward" : "forward");
        if (!wrote && keys.length === 0) {
            this.known = { start: target.selectionStart, end: target.selectionEnd };
        }
    }

    // A field that a tap handed its element to and that the engine never edits lets the element go too.
    finish() {
        const tapped = this.tapped;
        this.tapped = null;
        this.field = null;
        this.composition = null;
        this.showForms();
        this.blurActive();
        if (tapped && document.activeElement === tapped.target) {
            this.blurQuietly(tapped.target);
        }

        this.reportKeyboard();
    }

    // Ends the editing with the runtime and takes the elements and the forms of the fields out of the page.
    release() {
        this.fields = [];
        this.finish();
        for (const element of Object.values(this.elements)) {
            element.remove();
        }

        this.elements = {};
        this.active = null;
    }

    setFields(fields, tapSlop) {
        this.fields = fields;
        this.tapSlop = tapSlop;
        this.showForms();
    }

    showForms() {
        this.forms.show(this.fields, this.field, this.active, Object.values(this.elements));
    }

    submitForm(form) {
        this.showForms();
        this.forms.submit(form, this.fields, this.field, this.active);
    }

    // The canvas takes the focus on a press, as an element with a tab index, but the engine decides when the editing of a field ends. So a press never takes the focus from the element that edits, such as the press that browsers send after a tap, which would close the keyboard that the tap opened.
    keepEditingFocus(event) {
        if (this.isElement(document.activeElement)) {
            event.preventDefault();
        }
    }

    notePress(event) {
        for (const press of this.presses.values()) {
            press.shared = true;
        }

        this.presses.set(event.pointerId, { x: event.clientX, y: event.clientY, shared: this.presses.size > 0 });
    }

    // A tap on a field focuses its element inside the gesture, before the engine even sees the tap, as the engine taps it: a press that starts and ends on the field, travels less than the slop of the engine and shares the screen with no other pointer. Phones open their keyboard only for a focus inside a gesture, so an element that already has the focus, such as the one of a field that the app focused as its screen opened, takes it again.
    focusTapped(event) {
        const press = this.presses.get(event.pointerId);
        this.presses.delete(event.pointerId);
        const layout = this.page.layout;
        if (!press || press.shared || Math.hypot(event.clientX - press.x, event.clientY - press.y) >= layout.toPage([0, 0, this.tapSlop, 0]).width) {
            return;
        }

        const field = this.fields.find((each) => {
            const place = layout.toPage(each.bounds);
            return HaylenTextFields.isInside(place, press.x, press.y) && HaylenTextFields.isInside(place, event.clientX, event.clientY);
        });
        if (field === undefined) {
            return;
        }

        const target = this.element(HaylenTextFields.kindOf(field));
        this.configure(target, field);

        if (document.activeElement === target) {
            this.blurQuietly(target);
        }

        // A tap on another field hands the element to that field at once, empty, so the keys typed before the engine edits the field reach the field instead of the one that edited.
        if (!this.field || this.field.id !== field.id || this.active !== target) {
            this.tapped = { field, target, keys: [], wrote: false };
            this.composition = null;
            target.value = "";
        }

        target.focus({ preventScroll: true });
    }

    follow() {
        const canvas = Module.canvas;
        this.page.listen(canvas, "pointerdown", (event) => this.notePress(event), { capture: true });
        this.page.listen(canvas, "mousedown", (event) => this.keepEditingFocus(event), { capture: true });
        this.page.listen(canvas, "pointerup", (event) => this.focusTapped(event), { capture: true });
        this.page.listen(canvas, "pointercancel", (event) => this.presses.delete(event.pointerId), { capture: true });
        this.page.listen(document, "selectionchange", () => {
            if (this.active && document.activeElement === this.active) {
                this.report(this.active);
            }
        });

        if (window.visualViewport) {
            this.page.listen(window.visualViewport, "resize", () => this.followViewport());
            this.page.listen(window.visualViewport, "scroll", () => this.followViewport());
        }

        if (navigator.virtualKeyboard) {
            const overlaid = navigator.virtualKeyboard.overlaysContent;
            navigator.virtualKeyboard.overlaysContent = true;
            this.page.whenEnded(() => (navigator.virtualKeyboard.overlaysContent = overlaid));
            this.page.listen(navigator.virtualKeyboard, "geometrychange", () => this.reportKeyboard());
        }
    }
}

// The keys of the page and the focus of its elements. SDL listens for keys on the window once they leave the element that has the focus. The keys of other elements of the page reach those elements and never the app, which SDL skips by their time stamp. A field of the UI owns every key, so SDL never applies them twice, and its return, tab and escape become actions. The plain keyboard of `haylen.window.setKeyboardVisible` leaves keys to SDL and only takes their text.
class HaylenPageInput {
    constructor(page) {
        this.page = page;
        // The keys whose press reached the app, whose release reaches it too wherever the focus went in between, such as to the field that the press started editing, so no key stays held.
        this.held = new Set();
        // A browser goes through its history with the side buttons of a mouse, which belong to the app over its canvas.
        for (const type of ["pointerup", "mouseup"]) {
            page.listen(Module.canvas, type, (event) => {
                if (event.button > 2) {
                    event.preventDefault();
                }
            });
        }
    }

    // The modifiers go as the bits of shift, control, alt and the super key, from the lowest.
    static readModifiers(event) {
        return (event.shiftKey ? 1 : 0) | (event.ctrlKey ? 2 : 0) | (event.altKey ? 4 : 0) | (event.metaKey ? 8 : 0);
    }

    // The scrolls of wheels and trackpads reach the engine with their units: precise devices, which browsers report in pixels, move by the points of the page, and wheels by their steps, of three lines each.
    static readScroll(event) {
        const precise = event.deltaMode === WheelEvent.DOM_DELTA_PIXEL;
        const scale = precise ? -1 : event.deltaMode === WheelEvent.DOM_DELTA_LINE ? -1 / 3 : -10;
        return [event.deltaX * scale, event.deltaY * scale, precise ? 1 : 0, HaylenPageInput.readModifiers(event)];
    }

    // A browser sends `pointerdown` for the first button of the mouse that goes down and `pointerup` for the last one that comes up, and every other button that changes while one is held as a `pointermove` that names it. So an event of the mouse holds the changes that the engine hears, each 0 for a button that goes down, 1 for one that comes up and 2 for a move, of the left, the middle, the right, the back and the forward button.
    static readMouse(event) {
        const bit = [1, 4, 2, 8, 16][event.button];
        if (event.type !== "pointermove") {
            return bit === undefined ? [] : [event.type === "pointerdown" ? 0 : 1];
        }

        return bit === undefined ? [2] : [2, (event.buttons & bit) !== 0 ? 0 : 1];
    }

    // A change of the zoom or of the screen changes the pixels of the screen in each CSS pixel, which the drawable of the canvas follows, also where the box of the canvas keeps its size, such as when the window moves to a screen of another density.
    static watchDensity(page, changed) {
        const query = matchMedia("(resolution: " + (window.devicePixelRatio || 1) + "dppx)");
        page.listen(query, "change", () => {
            changed();
            HaylenPageInput.watchDensity(page, changed);
        }, { once: true });
    }

    // Other elements of the page own the keys they receive, such as the buttons of a plugin dialog or the fields of an editor next to the canvas, while the app owns the keys of the canvas, the body and the page.
    isForeign(target) {
        return target instanceof Element && target !== Module.canvas && target !== document.body && target !== document.documentElement && !this.page.textFields.isElement(target);
    }

    // The keys that a person reloads, zooms and inspects a page with and reaches its address bar with, with Control or, on a Mac, with Command.
    static isBrowserKey(event) {
        if (event.code === "F5" || event.code === "F12") {
            return true;
        }

        const command = event.ctrlKey || event.metaKey;
        const inspects = ["KeyI", "KeyJ", "KeyC"].includes(event.code) && command && (event.shiftKey || event.altKey);
        return inspects || (command && !event.altKey && (["r", "l"].includes(event.key.toLowerCase()) || ["+", "=", "-", "_", "0"].includes(event.key)));
    }

    // An input of the person belongs to the app on what the app owns and on the elements that the runtime lays over the canvas for plugins, native views and screen readers, while the rest of the page is of the site around it.
    isOfApp(target) {
        const layers = [this.page.overlays.layer, this.page.accessibility.layer, ...this.page.nativeViews.getLayers()];
        return !this.isForeign(target) || layers.some((layer) => layer !== null && layer.contains(target));
    }

    // A key that reaches the app goes on to SDL on the page, and to the worker in the Worker mode, whose page reads no key otherwise.
    reachApp(event) {
        if (this.page.worker !== null) {
            this.page.worker.forwardKey(event);
            return;
        }

        this.nameModifiers(event);
    }

    // SDL counts the modifier keys that went down while the page had the keyboard, while the browser names those that each event found held, such as a Shift that went down before the press that focuses the page. So the engine takes them right before SDL hears the event.
    nameModifiers(event) {
        if (this.page.runtimeReady) {
            this.page.callEngine("haylen_web_modifiers", ["number"], [HaylenPageInput.readModifiers(event)]);
        }
    }

    onKey(event) {
        if (event.type === "keyup" && this.held.delete(event.code)) {
            this.reachApp(event);
            return;
        }

        // A page that no key reloads is a trap, so the browser keeps its keys unless the app takes them.
        const ofBrowser = !this.page.options.takeBrowserKeys && HaylenPageInput.isBrowserKey(event);
        if (ofBrowser || this.isForeign(event.target)) {
            Module.haylenIgnoredKey = event.timeStamp;
            return;
        }

        // The element that a tap handed to a field takes the keys before the engine edits the field, and its action waits for the editing.
        const fields = this.page.textFields;
        const tapped = fields.tapped;
        if (tapped && event.target === tapped.target) {
            event.stopImmediatePropagation();
            const action = HaylenTextFields.readAction(event, tapped.field);
            if (action >= 0) {
                event.preventDefault();
                tapped.action = action;
            } else {
                fields.keepCaretKey(event, tapped);
            }

            return;
        }

        const field = fields.field;
        if (!field || !fields.isElement(event.target) || (field.id === 0 && event.type !== "keypress")) {
            if (event.type === "keydown") {
                this.held.add(event.code);
            }

            this.reachApp(event);
            return;
        }

        event.stopImmediatePropagation();

        const action = field.id === 0 ? -1 : HaylenTextFields.readAction(event, field);
        if (action >= 0) {
            event.preventDefault();
            // The browser tells a caret that moved in a later turn, so the engine hears of it before the action that follows it.
            fields.report(event.target);
            fields.act(action);
        }
    }

    // The focus moving to or from an element, such as a field, the canvas or the button of a plugin dialog, is no focus change of the page, so SDL reports only the focus of the window. The engine releases every held key when the window loses the focus, so the page forgets them then too. A blur of a field while the page keeps the focus means the user closed the keyboard or left the field, unless the engine ended the editing.
    onFocus(event) {
        if (event.target === window) {
            if (event.type === "blur") {
                this.held.clear();
            }

            return;
        }

        const fields = this.page.textFields;
        if (!fields.isElement(event.target) || event.type !== "blur" || fields.finishing) {
            return;
        }

        const target = event.target;
        setTimeout(() => {
            if (fields.field && fields.field.id !== 0 && fields.active === target && document.activeElement !== target && document.hasFocus()) {
                fields.act(3);
            }
        });
    }

    // These listeners are added when the page loads, before SDL adds its own, so they run first.
    listen() {
        for (const type of ["keydown", "keyup", "keypress"]) {
            this.page.listen(window, type, (event) => this.onKey(event), { capture: true });
        }

        for (const type of ["focus", "blur"]) {
            this.page.listen(window, type, (event) => this.onFocus(event), { capture: true });
        }

        // Safari goes back to the page before with a finger that comes from the left edge of the screen, unless the page cancels the touch as it starts. The app reads the pointer events, which go on, and a finger beside the canvas scrolls the page around it.
        this.page.listen(Module.canvas, "touchstart", (event) => event.preventDefault(), { passive: false });
    }

    // On the page, SDL follows window resizes only, so a canvas resized by the page layout and a change of the density announce themselves as a window resize, and SDL leaves out the units of scrolls. SDL sizes the canvas from whole points at every resize, so the engine sizes it after SDL by the pixels of the page.
    followCanvas() {
        const announceResize = () => window.dispatchEvent(new Event("resize"));
        this.page.listen(window, "resize", () => this.page.callEngine("haylen_web_canvas_resized", [], []));
        this.page.observeSize(Module.canvas, announceResize);
        HaylenPageInput.watchDensity(this.page, announceResize);
        for (const type of ["pointerdown", "pointermove", "pointerup"]) {
            this.page.listen(Module.canvas, type, (event) => this.nameModifiers(event), { capture: true });
        }

        this.page.listen(Module.canvas, "wheel", (event) => {
            this.page.callEngine("haylen_web_scroll", ["number", "number", "number", "number", "number"], [...HaylenPageInput.readScroll(event), event.timeStamp]);
            event.preventDefault();
        }, { passive: false });
    }
}

// The audio outputs of the engine, one per audio device, and their contexts. The engine side mixes blocks of interleaved samples, on the page or in the worker of the Worker mode, and posts them through a `MessagePort` to an `AudioWorkletNode`, whose processor in `haylen-audio-worklet.js` plays them from a ring buffer that holds `capacity` frames. The page owns the context and the node and hands the processor one end of a `MessageChannel` and the mixer the other, so in the Worker mode the blocks travel from the worker to the processor without passing through the page.
// The sample rate is the one that the engine asked for last, which is 0 in an app without audio, and tells a video that opens before the output what its sound has.
// The contexts of the outputs, one for each sample rate, stay from the first output on. So an app that runs again plays on the context that the person already unlocked, its processors load once, and no context closes while the next one opens, which some browsers refuse. A context whose outputs all stopped waits suspended, so a stopped app holds no audio hardware, and `dispose` closes every context for good.
// The speakers of the page are the channels that the destination of a context takes, which the page learns once its first context exists and again whenever the devices or the output of the context change, and which it rounds down to the channels of a layout of the mixer. Until then they are two, so the first output of the app plays stereo and the engine opens it again with every speaker once the page knows them. The route of the page moves at every later change: a new output of a context, a change of the media devices of the system, which browsers report without saying which device came or went, and other speakers of a destination. The page counts the moves, which the engine tells the app as route changes, while the first speakers that it learns are no move, since the app heard no route before them.
class HaylenPageAudio {
    static kLayoutChannels = [8, 6, 4, 2, 1];

    // How long the browser takes at most to give the sound back, before the ask of the app counts as refused.
    static kReclaimMilliseconds = 2000;

    constructor(page) {
        this.page = page;
        this.outputs = new Map();
        this.contexts = new Map();
        this.route = { channels: 2, changes: 0 };
        this.measured = false;
        this.sampleRate = 0;
    }

    // Browsers offer AudioWorklet only to pages served over https or from localhost, and some keep the `AudioWorkletNode` constructor elsewhere while their contexts have no `audioWorklet`. Such pages run without sound, and the engine logs why.
    isSupported() {
        return typeof AudioContext !== "undefined" && typeof AudioWorkletNode !== "undefined" && "audioWorklet" in AudioContext.prototype;
    }

    sharedContext(sampleRate) {
        let shared = this.contexts.get(sampleRate);
        if (shared !== undefined) {
            return shared;
        }

        const context = new AudioContext({ sampleRate, latencyHint: "interactive" });
        const worklet = this.page.runtimeFile("haylen-audio-worklet.js");
        shared = { context, worklet, ran: false, ready: context.audioWorklet.addModule(worklet), change: null };
        context.onstatechange = () => {
            shared.ran = shared.ran || context.state === "running";
            this.reportLocks();
        };
        context.onsinkchange = () => this.moveRoute(shared);
        this.contexts.set(sampleRate, shared);
        this.measureRoute(context);
        return shared;
    }

    getRoute() {
        return this.route;
    }

    static readChannels(context) {
        const available = context.destination.maxChannelCount;
        return HaylenPageAudio.kLayoutChannels.find((count) => count <= available) ?? 1;
    }

    // A context made after the first one reads the same speakers, unless they changed meanwhile without telling the page.
    measureRoute(context) {
        const channels = HaylenPageAudio.readChannels(context);
        const first = !this.measured;
        this.measured = true;
        this.setRoute(channels, !first && channels !== this.route.channels);
    }

    // The contexts play on the output of the browser, so the first of them reads the speakers that a move of the media devices leaves.
    moveRoute(shared) {
        if (shared !== undefined) {
            this.setRoute(HaylenPageAudio.readChannels(shared.context), true);
        }
    }

    // In the Worker mode the worker reads the route of the page from its state.
    setRoute(channels, moved) {
        if (channels === this.route.channels && !moved) {
            return;
        }

        this.route = { channels, changes: this.route.changes + (moved ? 1 : 0) };
        if (this.page.worker !== null) {
            this.page.worker.setState({ audioRoute: this.route });
        }
    }

    static reportFailure(action) {
        return (error) => console.error("The audio output could not " + action + ": " + error.message);
    }

    // Browsers run a context only once the user has interacted with the page, unless their autoplay policy lets it run on its own, and Safari on iOS suspends it again after interruptions. A resume without either only makes the browser warn, so the context then waits for the next tap, click or key. A context runs while any of its outputs started, and suspends once none did. One change of a context runs at a time, since WebKit refuses a suspend while a resume is under way, besides the resume of an input, and the context settles again once the change ended, as the outputs may have changed meanwhile.
    settle(shared) {
        const context = shared.context;
        if (shared.change !== null || context.state === "closed") {
            return;
        }

        const playing = this.isPlaying(shared);
        const activation = navigator.userActivation;
        const allowed = !activation || activation.hasBeenActive || shared.ran;
        let change = null;
        if (!playing && context.state === "running") {
            change = context.suspend().catch(HaylenPageAudio.reportFailure("suspend"));
        } else if (playing && context.state !== "running" && allowed) {
            change = context.resume().catch(HaylenPageAudio.reportFailure("resume"));
        }

        if (change === null) {
            return;
        }

        shared.change = change.then(() => {
            shared.change = null;
            this.settle(shared);
        });
    }

    isPlaying(shared) {
        return [...this.outputs.values()].some((output) => output.shared === shared && output.started);
    }

    // The processor takes its end of the channel as its first message, and the mixer the other end, with which it starts and stops the processor and posts it the blocks it mixes. The mixer never queues more than the ring buffer of the processor holds.
    connect(output) {
        const options = { channels: output.channels, capacity: output.capacity, reportFrames: output.blockFrames };
        const context = output.shared.context;
        const channel = new MessageChannel();
        context.destination.channelCount = output.channels;
        output.node = new AudioWorkletNode(context, "haylen-audio", { numberOfInputs: 0, numberOfOutputs: 1, outputChannelCount: [output.channels], processorOptions: options });
        output.node.port.postMessage(channel.port1, [channel.port1]);
        output.node.connect(context.destination);
        this.page.engine.connectAudio(output.device, channel.port2);
    }

    // The engine hears of an output that the browser refuses, whose context it does not create or whose processor does not load, and leaves the app without sound with the reason in its log, as it does for an output that the system refuses.
    fail(device, message) {
        this.page.engine.failAudio(device, message);
    }

    // Takes the context of the sample rate and connects the processor once it loaded, which may still be loading when the engine starts the output. An output that closed while the processor loaded is gone, whatever the loading gave.
    open(device, channels, sampleRate, blockFrames, capacity) {
        this.sampleRate = sampleRate;
        let shared;
        try {
            shared = this.sharedContext(sampleRate);
        } catch (error) {
            this.fail(device, "The browser refused the audio context of the output: " + error.message);
            return;
        }

        const output = { device, channels, blockFrames, capacity, shared, node: null, started: false };
        this.outputs.set(device, output);
        shared.ready.then(() => this.loaded(output), (error) => this.loadFailed(output, error));
    }

    isOpen(output) {
        return this.outputs.get(output.device) === output;
    }

    loaded(output) {
        if (!this.isOpen(output)) {
            return;
        }

        try {
            this.connect(output);
        } catch (error) {
            this.fail(output.device, "The browser refused the audio processor of the output: " + error.message);
        }

        this.page.video.connectSounds();
    }

    loadFailed(output, error) {
        if (this.isOpen(output)) {
            this.fail(output.device, "The audio processor \"" + output.shared.worklet + "\" could not be loaded: " + error.message);
        }
    }

    // An output that the browser refused has no context to start or stop.
    setStarted(device, started) {
        const output = this.outputs.get(device);
        if (output === undefined) {
            return;
        }

        output.started = started;
        this.settle(output.shared);
        this.reportLocks();
    }

    start(device) {
        this.setStarted(device, true);
    }

    stop(device) {
        this.setStarted(device, false);
    }

    // The browser releases the node of a closed output, whose processor the mixer ended, while the context stays for the next output.
    close(device) {
        const output = this.outputs.get(device);
        if (output === undefined) {
            return;
        }

        this.outputs.delete(device);
        if (output.node) {
            output.node.disconnect();
        }

        this.settle(output.shared);
        this.reportLocks();
    }

    // Closes every context once no output uses it, such as when the page that hosts the runtime goes away, and resolves once the browser closed them.
    dispose() {
        if (this.outputs.size > 0) {
            throw new Error("The audio contexts close only once the app stopped.");
        }

        const closing = [...this.contexts.values()].map((shared) => shared.context.close());
        this.contexts.clear();
        return Promise.all(closing);
    }

    // Whether the output that the engine started waits for the user, as browsers keep a context suspended until the first tap, click or key.
    isLocked(device) {
        const output = this.outputs.get(device);
        return output !== undefined && output.started && output.shared.context.state !== "running";
    }

    // In the Worker mode the worker reads which outputs wait for the user from the state of the page.
    reportLocks() {
        if (this.page.worker !== null) {
            this.page.worker.setState({ audioLocks: [...this.outputs.keys()].filter((device) => this.isLocked(device)) });
        }
    }

    // Describes the output of the app for `onStats`, which is unavailable while the app runs without sound, with what the mixer of the engine side reports.
    stats() {
        const [output] = this.outputs.values();
        if (!output) {
            return { available: false };
        }

        const context = output.shared.context;
        return { available: true, state: context.state, sampleRate: context.sampleRate, ...this.page.engine.mixerStats() };
    }

    // Every tap, click and key resumes the outputs the app keeps playing, unless the app is in the background.
    unlock() {
        if (document.visibilityState !== "visible" || this.page.engine.isPaused()) {
            return;
        }

        this.page.video.unlock();
        if (this.page.audioSession.isInterrupted()) {
            this.reclaim();
            return;
        }

        for (const shared of this.contexts.values()) {
            const waits = shared.change !== null;
            this.settle(shared);
            if (waits) {
                this.resumeWaiting(shared);
            }
        }
    }

    // Safari takes the resume of a page that a person touched before, and holds it back until one comes from inside an input, whose promise then settles with it. So an input resumes a context whose change still waits, such as after a tap during the download, before the app had any sound to resume.
    resumeWaiting(shared) {
        if (this.isPlaying(shared) && shared.context.state !== "running") {
            shared.context.resume().catch(HaylenPageAudio.reportFailure("resume"));
        }
    }

    // Asks for the sound that an interruption took and returns the promise of each context, which reports its failure and then answers whether the context runs. A browser may never tell the end by itself, such as after another tab took the speakers, and ends the interruption once the page plays again, while a call that still lasts keeps the sound. The promise of a resume that the browser holds back settles only once the context runs, so no other change of the context waits for it.
    reclaim() {
        const contexts = new Set([...this.outputs.values()].map((output) => output.shared.context));
        return [...contexts].map((context) => context.resume().catch(HaylenPageAudio.reportFailure("resume")).then(() => context.state === "running"));
    }

    // Answers the engine, which asks for the sound when the person wants to hear the app. A browser tells no refusal of a resume that it holds back, so the ask that got no sound within the bound counts as refused.
    endInterruption(id) {
        this.page.gated.settle(id, async () => {
            const resumed = Promise.all(this.reclaim()).then((running) => running.includes(true));
            const given = Promise.all([resumed, this.page.audioSession.whenActive()]).then(([running]) => running);
            const refused = new Promise((resolve) => setTimeout(() => resolve(false), HaylenPageAudio.kReclaimMilliseconds));
            if (await Promise.race([given, refused])) {
                return { state: "granted" };
            }

            return { state: "denied", message: "The browser did not give the sound back to the page, such as while a call or another app keeps it." };
        });
    }

    // Speakers that the person plugs in or takes away change the channels of the default output of every context. Pages served over plain `http` have no list of devices, and no audio either.
    follow() {
        for (const type of ["pointerdown", "touchend", "keydown"]) {
            this.page.listen(window, type, () => this.unlock(), { capture: true, passive: true });
        }

        if (navigator.mediaDevices) {
            this.page.listen(navigator.mediaDevices, "devicechange", () => this.moveRoute(this.contexts.values().next().value));
        }
    }
}

// The audio session of the page, `navigator.audioSession`, which decides how the sound of the app shares the speakers of a phone with other apps and whether the silent switch mutes it. A browser without it keeps the session that it picks itself and tells no interruption.
class HaylenAudioSession {
    constructor(page) {
        this.page = page;
        this.session = navigator.audioSession ?? null;
        this.siteType = null;
        this.refused = false;

        // What waits for the end of an interruption.
        this.waiting = [];
    }

    isSupported() {
        return this.session !== null;
    }

    isInterrupted() {
        return this.session !== null && this.session.state === "interrupted";
    }

    // Resolves once no interruption holds the session.
    whenActive() {
        if (!this.isInterrupted()) {
            return Promise.resolve();
        }

        return new Promise((resolve) => this.waiting.push(resolve));
    }

    // What the worker of the Worker mode reads of the session.
    state() {
        return { supported: this.isSupported(), interrupted: this.isInterrupted() };
    }

    // A browser whose permissions policy keeps the session from a page ignores the type without an error, so the page reads it back.
    apply(type) {
        this.siteType ??= this.session.type;
        this.session.type = type;
        if (this.session.type !== type && !this.refused) {
            this.refused = true;
            console.warn("The browser did not take the audio session of the app, so its sound shares the speakers as the browser decides. A page inside a frame takes it once the frame allows \"microphone\", as in allow=\"microphone\".");
        }
    }

    follow() {
        if (this.session === null) {
            return;
        }

        this.page.listen(this.session, "statechange", () => {
            if (this.page.worker !== null) {
                this.page.worker.setState({ audioSession: this.state() });
            }

            if (!this.isInterrupted()) {
                for (const resolve of this.waiting.splice(0)) {
                    resolve();
                }
            }
        });
    }

    // The site around an app that ended gets the session back that it had before.
    dispose() {
        if (this.siteType !== null) {
            this.session.type = this.siteType;
            this.siteType = null;
        }
    }
}

// The videos of the engine, which `VideoDecoder.cpp` drives: each plays in a video element that nothing shows, made from the bytes of its file. The element keeps the clock, the engine side copies its newest picture into wasm memory, and its sound leaves the element through a `MediaElementAudioSourceNode` of the context of the audio output into the processor `haylen-video-tap` of `haylen-audio-worklet.js`, which hands the samples back for the mixer of the engine. A browser that refuses to play sound before the user interacted with the page plays the video muted until the next tap, click or key. In the Worker mode the page posts each new picture of a video to the worker as an `ImageBitmap`, with what the element knows and its sound.
class HaylenPageVideos {
    constructor(page) {
        this.page = page;
        this.videos = new Map();
    }

    // The sound joins the context of the audio output of the engine once its processor runs. Until then the element stays muted, for as long as the app has no output, so no sound ever passes the mixer.
    connectSound(video) {
        const [output] = this.page.audio.outputs.values();

        if (video.tap !== null || !output || !output.node) {
            return;
        }

        const context = output.shared.context;
        const source = context.createMediaElementSource(video.element);
        const tap = new AudioWorkletNode(context, "haylen-video-tap", { numberOfInputs: 1, numberOfOutputs: 1, outputChannelCount: [2], channelCount: 2, channelCountMode: "explicit" });
        const silence = context.createGain();
        silence.gain.value = 0;
        tap.port.onmessage = (event) => this.heard(video, event.data);
        source.connect(tap);
        tap.connect(silence);
        silence.connect(context.destination);
        video.tap = { source, tap, silence };
        this.unmute(video);
    }

    // The output of the app opened, which may happen after its first videos, or again after the system refused it.
    connectSounds() {
        for (const video of this.videos.values()) {
            this.connectSound(video);
        }
    }

    // A browser pauses a playing element that gains its sound before the person interacted with the page, so the video asks to play again and goes on muted when the browser refuses.
    unmute(video) {
        video.element.muted = false;
        if (video.playing && video.element.paused && !video.element.ended) {
            this.start(video);
        }
    }

    heard(video, samples) {
        if (this.page.worker !== null) {
            this.page.worker.post({ type: "videoSound", id: video.id, samples, seeks: video.seeks }, [samples.buffer]);
        } else {
            video.samples.push(samples);
        }
    }

    // What the element knows, with a width of 0 until the metadata arrived.
    describe(video) {
        const element = video.element;
        const ready = element.readyState >= HTMLMediaElement.HAVE_METADATA;
        return {
            width: ready ? element.videoWidth : 0,
            height: ready ? element.videoHeight : 0,
            duration: ready && Number.isFinite(element.duration) ? element.duration : 0,
            sampleRate: this.page.audio.sampleRate,
            error: video.error,
            ended: element.ended,
            time: element.currentTime,
        };
    }

    // A picture is new once the time of the element moved since the last one that the worker took, and the page posts one at a time, so a slow worker gets the newest picture rather than a queue of them.
    follow(video) {
        if (!this.videos.has(video.id)) {
            return;
        }

        const element = video.element;
        const state = this.describe(video);
        const posted = JSON.stringify([state, video.seeks]);
        if (posted !== video.posted) {
            video.posted = posted;
            this.page.worker.post({ type: "videoState", id: video.id, state, seeks: video.seeks });
        }

        if (!video.capturing && !element.seeking && element.readyState >= HTMLMediaElement.HAVE_CURRENT_DATA && element.currentTime !== video.sentTime && element.videoWidth > 0) {
            this.capture(video);
        }

        requestAnimationFrame(() => this.follow(video));
    }

    capture(video) {
        const time = video.element.currentTime;
        const seeks = video.seeks;
        video.capturing = true;
        createImageBitmap(video.element).then((bitmap) => {
            video.capturing = false;

            if (!this.videos.has(video.id) || video.seeks !== seeks) {
                bitmap.close();
                return;
            }

            video.sentTime = time;
            this.page.worker.post({ type: "videoFrame", id: video.id, bitmap, seeks }, [bitmap]);
        }, (error) => {
            video.capturing = false;
            video.error = "The browser could not capture a picture of the video: " + error.message;
        });
    }

    open(id, type, parts) {
        const video = { id, url: URL.createObjectURL(new Blob(parts, { type })), element: null, canvas: null, context: null, shownTime: -1, error: "", tap: null, samples: [], waitingForUser: false, playing: false, capturing: false, sentTime: -1, seeks: 0, posted: "" };
        this.videos.set(id, video);
        const element = document.createElement("video");
        element.playsInline = true;
        element.muted = true;
        element.preload = "auto";
        element.addEventListener("error", () => {
            video.error = element.error ? element.error.message || "The browser could not play the video." : "The browser could not play the video.";
        });
        element.src = video.url;
        video.element = element;
        this.connectSound(video);

        if (this.page.worker !== null) {
            this.follow(video);
        }
    }

    info(id) {
        return this.describe(this.videos.get(id));
    }

    play(id, rate) {
        const video = this.videos.get(id);
        video.element.playbackRate = rate;
        video.playing = true;
        this.start(video);
    }

    start(video) {
        video.element.play().catch((error) => this.refusedPlay(video, error));
    }

    pause(id) {
        const video = this.videos.get(id);
        video.playing = false;
        video.element.pause();
    }

    // A browser that refuses to play sound before the person interacted with the page plays the video muted, and a video that refuses even that reports its error, while a play that a pause interrupted is no failure.
    refusedPlay(video, error) {
        if (error.name !== "NotAllowedError") {
            return;
        }

        video.element.muted = true;
        video.waitingForUser = true;
        video.element.play().catch((muted) => {
            if (muted.name !== "AbortError") {
                video.error = "The browser did not play the video: " + muted.message;
            }
        });
    }

    // Copies the newest picture into `pixels`, the RGBA bytes of `width` by `height` in wasm memory. An element that seeks still shows the picture it left, whatever its time and its ready state say. The answer is 0 while no new picture shows, 1 for a picture, 2 at the end and 3 for an error.
    frame(id, pixels, width, height) {
        const video = this.videos.get(id);
        const element = video.element;

        if (video.error) {
            return 3;
        }

        if (element.ended && element.currentTime === video.shownTime) {
            return 2;
        }

        if (element.seeking || element.readyState < HTMLMediaElement.HAVE_CURRENT_DATA || element.currentTime === video.shownTime || width <= 0 || height <= 0) {
            return 0;
        }

        if (!video.canvas || video.canvas.width !== width || video.canvas.height !== height) {
            video.canvas = new OffscreenCanvas(width, height);
            video.context = video.canvas.getContext("2d", { willReadFrequently: true });
        }

        video.context.drawImage(element, 0, 0, width, height);
        pixels.set(video.context.getImageData(0, 0, width, height).data);
        video.shownTime = element.currentTime;
        return 1;
    }

    // Copies the oldest samples that the processor handed over into `samples`, as many as fit, and returns how many it copied, as the decoder of the engine side does with the samples that the page posts.
    takeSound(id, samples) {
        return HaylenVideoDecoder.takeSamples(this.videos.get(id).samples, samples);
    }

    seek(id, seconds) {
        const video = this.videos.get(id);
        video.element.currentTime = seconds;
        video.shownTime = -1;
        video.sentTime = -1;
        video.samples = [];
        ++video.seeks;
    }

    time(id) {
        return this.videos.get(id).element.currentTime;
    }

    close(id) {
        const video = this.videos.get(id);
        this.videos.delete(id);
        video.element.pause();
        video.element.removeAttribute("src");
        video.element.load();

        if (video.tap) {
            video.tap.tap.port.postMessage({ ended: true });
            video.tap.tap.port.onmessage = null;
            video.tap.source.disconnect();
            video.tap.tap.disconnect();
            video.tap.silence.disconnect();
        }

        URL.revokeObjectURL(video.url);
    }

    // Videos that the browser muted until the user interacted with the page play their sound from the first tap, click or key.
    unlock() {
        for (const video of this.videos.values()) {
            if (video.waitingForUser) {
                video.waitingForUser = false;
                this.unmute(video);
            }
        }
    }

    closeAll() {
        for (const id of [...this.videos.keys()]) {
            this.close(id);
        }
    }
}

// The calls of the engine that a browser may refuse, which answer with a state of the vocabulary of `platform::SystemAnswer` once the browser settled them. In the Worker mode the state of the page reaches the worker before the answer, so the app that hears the answer reads the state that the call left, such as fullscreen.
class HaylenGatedCalls {
    constructor(page) {
        this.page = page;
    }

    answer(id, answer) {
        this.page.whenReady(() => {
            if (this.page.worker !== null) {
                this.page.worker.postLayout();
            }

            this.page.callEngine("haylen_web_answer_gated_call", ["number", "string"], [id, JSON.stringify(answer)]);
        });
    }

    // A failure of the code of a check or a request answers `unsupported` with its message, so the engine always hears back.
    settle(id, work) {
        Promise.resolve()
            .then(work)
            .then((answer) => this.answer(id, answer), (error) => this.answer(id, { state: "unsupported", message: "The browser failed to answer: " + error.message }));
    }

    // Answers the state of a name of the Permissions API, or nothing for a name that the browser does not know.
    static async queryPermission(name) {
        if (!navigator.permissions || typeof navigator.permissions.query !== "function") {
            return null;
        }

        try {
            return (await navigator.permissions.query({ name })).state;
        } catch (error) {
            if (error.name !== "TypeError") {
                throw error;
            }

            return null;
        }
    }
}

// Fullscreen covers the element that holds the canvas and the overlay of the runtime, so the fields and the views of plugins stay over the app. Browsers grant it only shortly after an input of the person, and Safari before 16.4 names it with its prefix. The Fullscreen API takes the screen to cover once the person let the page see every screen, and a page that is fullscreen on another screen moves there.
class HaylenFullscreen {
    constructor(page) {
        this.page = page;
        // The change that waits for the browser, which a newer change replaces.
        this.change = null;
        this.entered = false;
    }

    static current() {
        return document.fullscreenElement || document.webkitFullscreenElement;
    }

    // The app is fullscreen while the element that holds the canvas and the overlay covers the screen.
    isFullscreen() {
        return HaylenFullscreen.current() === Module.canvas.parentElement;
    }

    async apply(value, display) {
        const holder = Module.canvas.parentElement;
        const current = HaylenFullscreen.current();
        const target = this.page.screens.find(display);
        if (value && (current !== holder || target !== undefined)) {
            if (!holder.requestFullscreen && !holder.webkitRequestFullscreen) {
                return { state: "unsupported", message: "The browser has no Fullscreen API." };
            }

            try {
                await (holder.requestFullscreen ? holder.requestFullscreen(target !== undefined ? { screen: target } : {}) : holder.webkitRequestFullscreen());
            } catch (error) {
                return { state: "denied", message: "The browser refused fullscreen: " + error.message + " Browsers go fullscreen only shortly after an input of the person, such as a click or a key." };
            }

            this.entered = true;
            if (this.page.hasEnded()) {
                await this.release();
            }
        } else if (!value && current === holder) {
            this.entered = false;
            await HaylenFullscreen.leave();
        }

        return { state: "granted" };
    }

    static async leave() {
        await (document.exitFullscreen ? document.exitFullscreen() : document.webkitExitFullscreen());
    }

    // Leaves the fullscreen that the app entered, while one that the site around it entered stays.
    async release() {
        if (this.entered && this.isFullscreen()) {
            await HaylenFullscreen.leave();
        }

        this.entered = false;
    }

    // A newer change replaces the change that waits for the browser, whose call the page denies, and starts once the browser settled that change, so it starts from the mode that change left.
    set(id, value, display) {
        const previous = this.change;
        if (previous !== null) {
            this.page.gated.answer(previous.id, { state: "denied", message: "A newer change of fullscreen replaced this one before the window finished it." });
        }

        const change = { id, settled: this.after(previous, value, display) };
        this.change = change;
        this.page.gated.settle(id, () => this.finish(change));
    }

    async after(previous, value, display) {
        if (previous !== null) {
            await previous.settled.catch(() => undefined);
        }

        return this.apply(value, display);
    }

    async finish(change) {
        try {
            return await change.settled;
        } finally {
            if (this.change === change) {
                this.change = null;
            }
        }
    }
}

// The page locks the pointer to the canvas itself, in both modes, since only its request names the option `unadjustedMovement` of the Pointer Lock API, which gives the raw movement of the mouse. The browser locks it during an input of the person and settles the request through its promise, or through its events where the request returns no promise, and a lock that no event settles within the bound is one that the browser keeps waiting for an input of the person. A press of the mouse on the canvas locks the pointer again while the app keeps the mode `locked` after the browser let it go, such as at Escape, and every change of the lock tells the engine whether the mouse reports its raw movement.
class HaylenPointerLock {
    static kWaitMilliseconds = 5000;
    static kRefusal = "The browser locks the pointer only during a click or a key of the person, so the app locks it from one.";
    static kReplaced = "The app let the pointer go before the browser locked it.";
    static kNoRawMovement = "The browser gives no raw movement of the mouse, since its Pointer Lock API lacks the option \"unadjustedMovement\".";

    constructor(page) {
        this.page = page;
        this.wanted = false;
        this.wantedRaw = false;
        this.raw = false;
        this.reportedRaw = false;
    }

    isLocked() {
        return document.pointerLockElement === Module.canvas;
    }

    follow() {
        this.page.listen(Module.canvas, "pointerdown", (event) => this.relock(event));
        this.page.listen(document, "pointerlockchange", () => this.report());
    }

    lock(id, value, raw) {
        this.wanted = value;
        this.wantedRaw = raw;
        this.page.gated.settle(id, () => this.change(value, raw));
    }

    change(value, raw) {
        if (!value) {
            if (this.isLocked()) {
                document.exitPointerLock();
            }

            return { state: "granted" };
        }

        if (this.isLocked() && this.raw === raw) {
            return { state: "granted" };
        }

        if (typeof Module.canvas.requestPointerLock !== "function") {
            return { state: "unsupported", message: "The browser has no Pointer Lock API." };
        }

        return this.request(raw);
    }

    // Resolves with the answer of the browser. A browser whose request returns no promise lacks the option `unadjustedMovement`, so a lock that it grants for the raw movement ends at once.
    request(raw) {
        const pending = Module.canvas.requestPointerLock(raw ? { unadjustedMovement: true } : undefined);
        if (!(pending instanceof Promise)) {
            return this.wait().then((answer) => this.withoutPromise(answer, raw));
        }

        return pending.then(
            () => this.granted(raw),
            (error) => (error.name === "NotSupportedError" ? { state: "unsupported", message: HaylenPointerLock.kNoRawMovement } : { state: "denied", message: HaylenPointerLock.kRefusal }),
        );
    }

    // A lock that the browser grants after the app let the pointer go ends at once, or the pointer would stay in an app that shows its cursor.
    granted(raw) {
        if (!this.wanted) {
            document.exitPointerLock();
            return { state: "denied", message: HaylenPointerLock.kReplaced };
        }

        this.raw = raw;
        this.report();
        return { state: "granted" };
    }

    withoutPromise(answer, raw) {
        if (!raw) {
            return answer.state === "granted" ? this.granted(false) : answer;
        }

        if (this.isLocked()) {
            document.exitPointerLock();
        }

        return { state: "unsupported", message: HaylenPointerLock.kNoRawMovement };
    }

    wait() {
        return new Promise((resolve) => {
            const settle = (answer) => {
                clearTimeout(timer);
                document.removeEventListener("pointerlockchange", changed);
                document.removeEventListener("pointerlockerror", failed);
                resolve(answer);
            };
            const changed = () => settle(this.isLocked() ? { state: "granted" } : { state: "denied", message: HaylenPointerLock.kRefusal });
            const failed = () => settle({ state: "denied", message: HaylenPointerLock.kRefusal });
            const timer = setTimeout(failed, HaylenPointerLock.kWaitMilliseconds);
            document.addEventListener("pointerlockchange", changed);
            document.addEventListener("pointerlockerror", failed);
        });
    }

    // The answer of a press reaches the engine through the change of the lock alone, since the mode of the app stays `locked` either way.
    relock(event) {
        if (event.pointerType !== "mouse" || !this.wanted || this.isLocked()) {
            return;
        }

        this.request(this.wantedRaw);
    }

    report() {
        const raw = this.isLocked() && this.raw;
        if (raw === this.reportedRaw) {
            return;
        }

        this.reportedRaw = raw;
        this.page.callEngine("haylen_web_raw_mouse", ["number"], [raw ? 1 : 0]);
    }

    // Lets the pointer go for an app that ended, so no later press locks it again.
    release() {
        this.wanted = false;
        if (this.isLocked()) {
            document.exitPointerLock();
        }
    }
}

// The browser releases a wake lock whenever the page hides, so the page asks for it again each time it shows while the app keeps the screen on, and answers the app with the first request.
class HaylenWakeLock {
    constructor(page) {
        this.page = page;
        this.kept = false;
        this.lock = null;
        this.requesting = null;
    }

    follow() {
        this.page.listen(document, "visibilitychange", () => {
            if (navigator.wakeLock) {
                this.request();
            }
        });
    }

    request() {
        if (!this.kept || this.lock) {
            return Promise.resolve({ state: "granted" });
        }

        if (document.visibilityState !== "visible") {
            return Promise.resolve({ state: "denied", message: "The browser keeps the screen on only for a page that shows, so the page asks again once it shows." });
        }

        if (this.requesting) {
            return this.requesting;
        }

        this.requesting = navigator.wakeLock
            .request("screen")
            .then((lock) => this.taken(lock), (error) => ({ state: "denied", message: "The browser refused to keep the screen on: " + error.message }))
            .finally(() => {
                this.requesting = null;
            });
        return this.requesting;
    }

    taken(lock) {
        this.lock = lock;
        lock.addEventListener("release", () => {
            if (this.lock === lock) {
                this.lock = null;
            }
        });

        if (!this.kept) {
            this.release();
        }

        return { state: "granted" };
    }

    keepOn(id, value) {
        this.page.gated.settle(id, () => {
            this.kept = value;

            if (!value) {
                this.release();
                return { state: "granted" };
            }

            if (!navigator.wakeLock) {
                return { state: "unsupported", message: "The browser has no Screen Wake Lock API, so the screen follows the settings of the system." };
            }

            return this.request();
        });
    }

    // Lets the screen turn off, also when the page shows again. A lock counts as gone from here on, since a browser may tell its end only later, when the app already keeps the screen on again with a lock of its own.
    release() {
        this.kept = false;
        const lock = this.lock;
        this.lock = null;
        if (lock !== null) {
            lock.release();
        }
    }
}

// Browsers let a page write the clipboard only in a secure context, served over https or from localhost, and during an input of the person. Chromium reads it for a page that the person allowed, and the other browsers show a paste control at each read. So a write and a read answer the engine once the browser settles them, and a paste of the person into a field of the UI takes the text of the last paste of the page or the last text it wrote.
// Safari starts a write only inside the handler of an input of the person, while the app asks for a write in a later frame, so every lift of a pointer and every key that the app gets starts a write whose text is a promise, the reservation of that input, which the first write of the app resolves while the input is still active, as Chromium and Firefox count it. A reservation that no write uses ends without writing anything.
// What the person clicks, types and pastes in the site around the app stays with the site: a reservation there would stand in the way of a copy button of the site, and a paste into a field of the site may hold what the app has no business with.
class HaylenClipboard {
    constructor(page) {
        this.page = page;
        this.text = "";
        this.reservation = null;
    }

    follow() {
        const input = this.page.input;
        this.page.listen(window, "paste", (event) => {
            if (input.isOfApp(event.target)) {
                this.keep(event.clipboardData.getData("text/plain"));
            }
        }, { capture: true });
        this.page.listen(window, "pointerup", (event) => {
            if (input.isOfApp(event.target)) {
                this.reserve();
            }
        }, { capture: true });
        this.page.listen(window, "keydown", (event) => {
            if (!event.repeat && input.isOfApp(event.target)) {
                this.reserve();
            }
        }, { capture: true });
    }

    // The worker of the Worker mode reads the text from the state of the page.
    keep(text) {
        this.text = text;
        if (this.page.worker !== null) {
            this.page.worker.setState({ clipboard: text });
        }
    }

    // A browser without the active input of the person, a clipboard item or the write of items takes the writes of the app alone.
    static canReserve() {
        return Boolean(navigator.userActivation) && typeof ClipboardItem === "function" && Boolean(navigator.clipboard) && typeof navigator.clipboard.write === "function";
    }

    reserve() {
        if (!HaylenClipboard.canReserve()) {
            return;
        }

        this.release();
        const reservation = { resolve: null, reject: null, outcome: null };
        const blob = new Promise((resolve, reject) => {
            reservation.resolve = resolve;
            reservation.reject = reject;
        });
        // The rejection of a release only tells the browser to write nothing, and a browser that refused the write never reads the text, so the page hears it itself instead of leaving it as an error of the page.
        blob.catch(() => undefined);
        // The outcome is the error of the write, or null once it reached the clipboard, which the write of the app that uses the reservation answers with.
        reservation.outcome = navigator.clipboard.write([new ClipboardItem({ "text/plain": blob })]).then(
            () => null,
            (error) => error,
        );
        this.reservation = reservation;
    }

    // Ends the reservation that no write used, so its write of the clipboard ends with nothing written, and returns its outcome.
    release() {
        const reservation = this.reservation;
        if (reservation === null) {
            return Promise.resolve(null);
        }

        this.reservation = null;
        reservation.reject(new DOMException("No write of the app used the input of the person.", "AbortError"));
        return reservation.outcome;
    }

    // The reservation of the input that is still active, which only one write uses.
    take() {
        const reservation = this.reservation;
        if (reservation === null || !navigator.userActivation.isActive) {
            return null;
        }

        this.reservation = null;
        return reservation;
    }

    // A page that is no secure context has no clipboard in any browser, so the answer names where the page comes from and how to open it with one.
    static unavailable(action) {
        if (!window.isSecureContext) {
            return { state: "unsupported", message: "The page cannot " + action + " the clipboard, because browsers give the clipboard only to pages served over https or from localhost, and this page comes from \"" + location.origin + "\". Open the page over https, or from localhost on the machine that serves it." };
        }

        return { state: "unsupported", message: "The page cannot " + action + " the clipboard, because this browser offers pages no clipboard." };
    }

    static refused(error) {
        return { state: "denied", message: "The browser refused to write the clipboard: " + error.message + " Browsers write it only during an input of the person, such as a click or a key." };
    }

    write(id, text) {
        this.page.gated.settle(id, async () => {
            if (!navigator.clipboard || typeof navigator.clipboard.writeText !== "function") {
                return HaylenClipboard.unavailable("write");
            }

            const reservation = this.take();
            if (reservation !== null) {
                reservation.resolve(new Blob([text], { type: "text/plain" }));
                const error = await reservation.outcome;
                if (error !== null) {
                    return HaylenClipboard.refused(error);
                }

                this.keep(text);
                return { state: "granted" };
            }

            // The write of an expired reservation ends before the write of the app starts, since a browser refuses a write while another one is pending.
            await this.release();
            try {
                await navigator.clipboard.writeText(text);
            } catch (error) {
                return HaylenClipboard.refused(error);
            }

            this.keep(text);
            return { state: "granted" };
        });
    }

    read(id) {
        this.page.gated.settle(id, async () => {
            if (!navigator.clipboard || typeof navigator.clipboard.readText !== "function") {
                return HaylenClipboard.unavailable("read");
            }

            try {
                const text = await navigator.clipboard.readText();
                return { state: "granted", text };
            } catch (error) {
                const refused = (await HaylenGatedCalls.queryPermission("clipboard-read")) === "denied";
                const message = refused ? "The person has not allowed the page to read the clipboard, which the settings of the site in the browser allow again." : "The browser did not let the page read the clipboard: " + error.message;
                return { state: "denied", message };
            }
        });
    }
}

// The notices of what the site ships lie in the folder `licenses` next to the runtime, and the page downloads each file as the app asks for it, so no page that never shows them pays for them.
class HaylenNotices {
    constructor(page) {
        this.page = page;
    }

    read(id, file) {
        this.page.gated.settle(id, async () => {
            const address = this.page.runtimeFile("licenses/" + file);
            try {
                const response = await fetch(address);
                if (!response.ok) {
                    return HaylenNotices.failed(address, "The server answered with the status " + response.status + ".");
                }

                return { state: "granted", text: await response.text() };
            } catch (error) {
                return HaylenNotices.failed(address, "The browser says: " + error.message);
            }
        });
    }

    static failed(address, reason) {
        return { state: "unsupported", message: "The page could not download the notice \"" + address + "\" of the app. " + reason + " Serve the folder \"licenses\" of the site next to its other files." };
    }
}

// The orientation of the app is its lock, which the engine declares from the `orientation` of `haylen.json` as the app starts and which `window.lockOrientationAsync` changes, as 0 for landscape, 1 for portrait and 2 for any. A phone or a tablet turns the screen for a native app, but a browser locks it only where the Screen Orientation API allows, which usually means a fullscreen page, so a handheld page held the other way shows the turn screen of the page shell until the device turns or the person plays without turning, while the app runs under it with its whole design in the window.
class HaylenOrientation {
    static kNames = ["landscape", "portrait", "any"];

    constructor(page) {
        this.page = page;
        this.wanted = 2;
        this.handheld = page.device.handheld;
        this.turnShown = false;
        // The person plays in the shape that the device has, such as on a phone whose system keeps it upright, until the app asks for another orientation.
        this.keptShape = false;
    }

    // The screen counts as portrait or landscape by the Screen Orientation API, or by the shape of the page where the browser lacks it.
    static current() {
        const type = screen.orientation ? screen.orientation.type : matchMedia("(orientation: portrait)").matches ? "portrait" : "landscape";
        return type.startsWith("portrait") ? 1 : 0;
    }

    updateTurnScreen() {
        const wanted = this.wanted;
        const turn = wanted !== 2 && !this.keptShape && this.handheld.matches && HaylenOrientation.current() !== wanted;
        if (turn === this.turnShown) {
            return;
        }

        this.turnShown = turn;
        if (turn) {
            this.page.textFields.cover();
        }

        this.page.notify("onTurnDevice", { turn, orientation: HaylenOrientation.kNames[wanted] });
    }

    // Browsers refuse the lock outside fullscreen pages on phones, which the turn screen then covers, so the page asks again whenever it enters fullscreen. It answers whether the browser took the lock, with a state of the vocabulary of `platform::SystemAnswer`.
    async apply() {
        const orientation = screen.orientation;
        const wanted = this.wanted;
        this.updateTurnScreen();
        if (!orientation || !orientation.lock) {
            return { state: "unsupported", message: "The browser cannot lock the orientation of the screen, since it lacks the Screen Orientation API." };
        }

        if (wanted === 2) {
            orientation.unlock();
            return { state: "granted" };
        }

        try {
            await orientation.lock(HaylenOrientation.kNames[wanted]);
            return { state: "granted" };
        } catch (error) {
            this.updateTurnScreen();
            return { state: "unsupported", message: "The browser keeps the orientation of the screen, which it locks only for a fullscreen page on a phone or a tablet: " + error.message };
        }
    }

    // Takes the turn screen away for a person who does not turn the device. A browser that locks the screen turns the app for them once the page is fullscreen, which only an input of the person allows, and in any other one the app plays in the window as it is.
    async playAnyway() {
        const lockable = typeof screen.orientation?.lock === "function";
        const entered = lockable && (await this.page.fullscreen.apply(true, "")).state === "granted";
        const locked = entered && (await this.apply()).state === "granted";
        this.keptShape = !locked;
        this.updateTurnScreen();
    }

    lock(id, value) {
        this.keptShape = this.keptShape && value === this.wanted;
        this.wanted = value;
        this.page.gated.settle(id, () => this.apply());
    }

    // Frees the orientation and takes the turn screen away with the app that asked for them.
    async release() {
        if (this.wanted !== 2) {
            this.wanted = 2;
            await this.apply();
        }
    }

    follow() {
        const update = () => this.updateTurnScreen();
        const apply = () => this.apply();
        if (screen.orientation) {
            this.page.listen(screen.orientation, "change", update);
        }

        this.page.listen(matchMedia("(orientation: portrait)"), "change", update);
        this.page.listen(this.handheld, "change", update);
        this.page.listen(document, "fullscreenchange", apply);
        this.page.listen(document, "webkitfullscreenchange", apply);
    }
}

// The editor contract of `Module.haylen.editor`, version 6 of `protocol`, whose requests the engine side answers: the `HaylenEditorHost` of `haylen-runtime.js` on the page, or the worker in the Worker mode, whose bridge answers the request `plugins` on the page, where the web parts of plugins run.
class HaylenEditor {
    constructor(engine, extensions) {
        this.protocol = 6;
        this.engine = engine;
        this.extensions = extensions;
    }

    request(method, params) {
        return this.engine.request(method, params ?? {});
    }

    static failure(code, message) {
        return Object.assign(new Error(message), { code });
    }
}

// The editor contract of the Worker mode, whose requests go to the worker, and `hello` reports `workerHosting`. The page adds what only it can do: `heartbeat()` answers the milliseconds since the worker last answered, which grow while code of the app holds the worker, and `terminate()` ends the worker at once, rejects every request that waits with the code `terminated` and releases what the page holds for the runtime.
class HaylenWorkerEditor extends HaylenEditor {
    heartbeat() {
        return performance.now() - this.engine.heartbeat;
    }

    terminate() {
        return this.engine.terminate();
    }
}

// The WebRTC connections of the app, which `PeerConnections.cpp` drives by the id of each one. Browsers run WebRTC only on the page, so in the Worker mode the worker reaches them through messages and the bytes of each message cross to the worker. Each connection has three data channels that both sides make with the same ids, so neither announces them, in the order of `PeerConnection.Channel` of the plugin contract: one that delivers every message once and in order, one that delivers every message once in any order and one that sends nothing again. The signals of a connection are JSON with its `description` or a `candidate` of its network, and the work of each connection runs in the order its signals arrive, so a candidate never reaches the connection before the description it belongs to.
class HaylenPeerConnections {
    static kChannels = [{ id: 0, ordered: true }, { id: 1, ordered: false }, { id: 2, ordered: false, maxRetransmits: 0 }];
    static kStatsMilliseconds = 1000;

    constructor(page) {
        this.page = page;
        this.connections = new Map();
    }

    // A browser without WebRTC or a configuration that it refuses fails the connection, which then closes.
    open(id, configuration) {
        if (typeof RTCPeerConnection === "undefined") {
            this.end(id, "This browser has no WebRTC, so the app cannot connect to other players directly.");
            return;
        }

        let connection;
        try {
            connection = new RTCPeerConnection(JSON.parse(configuration));
        } catch (error) {
            this.end(id, "The browser refused the configuration of the WebRTC connection: " + error.message);
            return;
        }

        const entry = { connection, channels: [], open: 0, work: Promise.resolve(), timer: null };
        this.connections.set(id, entry);
        connection.onicecandidate = (event) => {
            if (event.candidate !== null) {
                this.page.callEngine("haylen_web_peer_signal", ["number", "string"], [id, JSON.stringify({ candidate: event.candidate.toJSON() })]);
            }
        };
        connection.onconnectionstatechange = () => {
            if (connection.connectionState === "failed") {
                const opened = entry.open === entry.channels.length;
                this.fail(id, opened ? "The WebRTC connection to the other player was lost, such as when one of the two lost the network." : "The WebRTC connection found no way between the networks of the two players. Some networks let players meet only through a TURN server, which \"iceServers\" names.");
            }
        };
        entry.channels = HaylenPeerConnections.kChannels.map((options, channel) => {
            const dataChannel = connection.createDataChannel("haylen-" + channel, { negotiated: true, ...options });
            dataChannel.binaryType = "arraybuffer";
            dataChannel.onopen = () => this.channelOpened(id, entry);
            dataChannel.onmessage = (event) => this.page.callEngine("haylen_web_peer_received", ["number", "number", "buffers"], [id, channel, [new Uint8Array(event.data)]]);
            dataChannel.onclose = () => this.end(id, null);
            return dataChannel;
        });
    }

    // The connection opened once every channel opened, and from then on the page measures its round trip.
    channelOpened(id, entry) {
        entry.open += 1;
        if (entry.open < entry.channels.length) {
            return;
        }

        this.page.callEngine("haylen_web_peer_opened", ["number"], [id]);
        entry.timer = setInterval(() => this.measure(id, entry), HaylenPeerConnections.kStatsMilliseconds);
    }

    // The round trip is the one of the pair of network candidates that carries the connection, and a connection that ended meanwhile reports nothing.
    measure(id, entry) {
        entry.connection.getStats().then(
            (report) => {
                if (this.connections.get(id) !== entry) {
                    return;
                }

                for (const stats of report.values()) {
                    if (stats.type === "candidate-pair" && stats.nominated && stats.state === "succeeded" && stats.currentRoundTripTime !== undefined) {
                        this.page.callEngine("haylen_web_peer_measured", ["number", "number"], [id, stats.currentRoundTripTime]);
                        return;
                    }
                }
            },
            (error) => {
                if (this.connections.get(id) === entry) {
                    this.fail(id, "The WebRTC connection could not measure its round trip: " + error.message);
                }
            },
        );
    }

    // Runs the work of a connection after the work before it, and a step that fails fails the connection.
    queue(id, work) {
        const entry = this.connections.get(id);
        if (entry === undefined) {
            return;
        }

        entry.work = entry.work.then(() => work(entry.connection)).catch((error) => this.fail(id, "The WebRTC connection could not negotiate with the other player: " + error.message));
    }

    offer(id) {
        this.queue(id, async (connection) => {
            await connection.setLocalDescription(await connection.createOffer());
            this.page.callEngine("haylen_web_peer_signal", ["number", "string"], [id, JSON.stringify({ description: connection.localDescription.toJSON() })]);
        });
    }

    // An offer of the other side gets the answer of this side, and a signal that is no JSON fails the connection.
    signal(id, text) {
        this.queue(id, async (connection) => {
            const signal = JSON.parse(text);
            if (signal.candidate !== undefined) {
                await connection.addIceCandidate(signal.candidate);
                return;
            }

            await connection.setRemoteDescription(signal.description);
            if (signal.description.type === "offer") {
                await connection.setLocalDescription(await connection.createAnswer());
                this.page.callEngine("haylen_web_peer_signal", ["number", "string"], [id, JSON.stringify({ description: connection.localDescription.toJSON() })]);
            }
        });
    }

    // A message for a channel that no longer opens is dropped, like the browser drops data sent while a connection closes, since the end of the connection follows. A channel that refuses a message fails the connection.
    send(id, channel, bytes) {
        const entry = this.connections.get(id);
        if (entry === undefined || entry.channels[channel].readyState !== "open") {
            return;
        }

        try {
            entry.channels[channel].send(bytes);
        } catch (error) {
            this.fail(id, "The WebRTC connection could not send a message: " + error.message);
        }
    }

    fail(id, message) {
        if (this.connections.has(id)) {
            this.end(id, message);
        }
    }

    // Ends the connection once, with the sentence of its failure if it failed, and tells the engine.
    end(id, message) {
        const known = this.connections.has(id);
        this.release(id);
        if (message !== null) {
            this.page.callEngine("haylen_web_peer_failed", ["number", "string"], [id, message]);
        }

        if (known || message !== null) {
            this.page.callEngine("haylen_web_peer_closed", ["number"], [id]);
        }
    }

    // Ends the connection without telling the engine.
    release(id) {
        const entry = this.connections.get(id);
        if (entry === undefined) {
            return;
        }

        this.connections.delete(id);
        clearInterval(entry.timer);
        for (const dataChannel of entry.channels) {
            dataChannel.onopen = null;
            dataChannel.onmessage = null;
            dataChannel.onclose = null;
        }

        entry.connection.onicecandidate = null;
        entry.connection.onconnectionstatechange = null;
        entry.connection.close();
    }

    // Ends every connection, once the worker that held them ended without releasing them.
    releaseEvery() {
        for (const id of [...this.connections.keys()]) {
            this.release(id);
        }
    }
}

// The native views of the GUIs, each one an element that the web module of a plugin makes through the factory it added with `context.views.add`, which the page places where the node of the view lies. With WebGPU the views lie over the canvas, and the content of the GUI over a view draws into an overlay canvas right over it. With WebGL2 the views lie under the canvas, which the GUI erases where each view shows. Either way the parts of a view that the GUI covers take the pointer through interceptors that hand it to the canvas.
class HaylenNativeViews {
    static kModes = ["layered", "texture", "stream"];
    static kInteractions = ["cooperative", "nativeFirst", "none"];
    static kEvents = { ready: 0, failed: 1, preferredSize: 2, focused: 3, blurred: 4, focusNext: 5, focusPrevious: 6, plugin: 7 };
    static kPointerPhases = ["down", "move", "up", "cancel", "wheel", "enter", "leave"];
    static kPointerDevices = ["mouse", "touch", "pen"];
    static kPointerButtons = ["left", "right", "middle", "back", "forward"];
    static kForwarded = ["pointerdown", "pointermove", "pointerup", "pointercancel", "pointerover", "pointerout", "pointerenter", "pointerleave", "wheel"];
    static kEventTypes = ["number", "number", "number", "number", "string", "string", "string", "string"];
    // The place of the mark in the values of a frame that tells whether the view shows.
    static kVisible = 19;
    // The distance in page pixels that a drag travels on a `cooperative` view before an area of the GUI around it takes it, the slop of the scroll areas of the UI.
    static kSlop = 12;
    // The elements that Tab reaches in the order of the page, among which the focus enters the element of a view at its first or its last one.
    static kTabbable = "a[href], area[href], button, input, select, textarea, iframe, object, embed, summary, audio[controls], video[controls], [contenteditable], [tabindex]";

    constructor(page) {
        this.page = page;
        this.factories = new Map();
        this.views = new Map();
        this.overlays = new Map();
        this.freeStreams = new Map();
        this.nextStream = 1;
        this.cutouts = false;
        // The windows that show views by their output, 0 for the page.
        this.windows = new Map();
    }

    // The window of the page, or of an output that is open, which lays its layer out once a view or an overlay needs it.
    findWindow(output) {
        const shown = this.windows.get(output);
        if (shown !== undefined) {
            return shown;
        }

        const opened = output === 0 ? { window, canvas: Module.canvas, drawableWidth: () => this.page.layout.drawableWidth } : this.page.outputs.findWindow(output);
        if (opened === null) {
            return null;
        }

        const made = new HaylenNativeViewsWindow(output, opened, output === 0 && this.cutouts, () => this.layout());
        this.windows.set(output, made);
        return made;
    }

    // The layers of the page that hold the native views, none before the first view shows.
    getLayers() {
        const shown = this.windows.get(0);
        return shown === undefined ? [] : [shown.layer, shown.regions];
    }

    // The canvas of the page gives way to another one, whose graphics API may stack the views another way, so the next view lays a layer out anew.
    leaveCanvas() {
        this.windows.get(0)?.remove();
        this.windows.delete(0);
    }

    // The views of an output that closes fail, since their elements went with its window.
    closeWindow(output) {
        const closed = this.windows.get(output);
        if (closed === undefined) {
            return;
        }

        this.windows.delete(output);
        for (const entry of this.views.values()) {
            if (entry.host === closed) {
                this.fail(entry.id, "The output that showed the native view \"" + entry.name + "\" of the plugin \"" + entry.plugin + "\" closed, so the view went with its window.");
            }
        }
    }

    // Adds the factory of the views of one name of a plugin, which receives the request of each view and returns, or settles as, its view: `{element, setParams, focus, setVisible, pointer, key, text, release}`, where only `element` is required, and only for a view of the `layered` mode, while a view without `setParams` fails once the app changes its parameters. The function `focus` takes `"first"` or `"last"`, the control of the view that the focus enters at.
    add(plugin, name, factory) {
        if (typeof factory !== "function") {
            throw new Error("The plugin \"" + plugin + "\" adds the native view \"" + name + "\" with a function that makes it.");
        }

        const key = plugin + "." + name;
        if (this.factories.has(key)) {
            throw new Error("The plugin \"" + plugin + "\" already added the native view \"" + name + "\".");
        }

        this.factories.set(key, factory);
        return new HaylenConnection(() => this.factories.delete(key));
    }

    report(id, kind, values) {
        const { width, height, name, data, code, message } = { width: 0, height: 0, name: "", data: "", code: "", message: "", ...values };
        this.page.callEngine("haylen_web_native_view_event", HaylenNativeViews.kEventTypes, [id, kind, width, height, name, data, code, message]);
    }

    fail(id, message, code = "") {
        if (this.views.has(id)) {
            this.report(id, HaylenNativeViews.kEvents.failed, { code: String(code), message });
        }
    }

    // Makes the request that the factory receives, whose sizes are in page pixels.
    createRequest(entry) {
        const id = entry.id;
        return {
            id,
            plugin: entry.plugin,
            name: entry.name,
            params: entry.params,
            mode: HaylenNativeViews.kModes[entry.mode],
            interaction: HaylenNativeViews.kInteractions[entry.interaction],
            focusable: entry.focusable,
            stream: entry.stream === null ? null : entry.stream.stream,
            emit: (event, data) => this.views.get(id) === entry && this.report(id, HaylenNativeViews.kEvents.plugin, { name: event, data: JSON.stringify(data ?? null) }),
            setPreferredSize: (width, height) => this.views.get(id) === entry && this.report(id, HaylenNativeViews.kEvents.preferredSize, { width: width * entry.host.scale(), height: height * entry.host.scale() }),
            fail: (message) => this.fail(id, message),
        };
    }

    // A view of the `stream` mode takes a video stream of its plugin that no other view uses, since video streams last as long as the process.
    takeStream(plugin) {
        const free = this.freeStreams.get(plugin);
        if (free !== undefined && free.length > 0) {
            return free.pop();
        }

        const name = "haylen-native-view-" + this.nextStream++;
        return { name, stream: this.page.streams.openVideo(plugin, name) };
    }

    giveBackStream(plugin, stream) {
        if (!this.freeStreams.has(plugin)) {
            this.freeStreams.set(plugin, []);
        }

        this.freeStreams.get(plugin).push(stream);
    }

    // Makes a view in the window of the output that shows its GUI, or of the page for the output 0.
    create(id, plugin, name, params, mode, interaction, focusable, cutouts, output) {
        this.cutouts = cutouts;
        const entry = { id, plugin, name, params: JSON.parse(params), mode, interaction, focusable, host: this.findWindow(output), stream: null, view: null, late: false, shown: false, box: null, wrapper: null, before: null, after: null, leaving: null, interceptors: [], values: null, regions: null, pending: null, drag: null };
        if (HaylenNativeViews.kModes[mode] === "stream") {
            entry.stream = this.takeStream(plugin);
        }

        this.views.set(id, entry);
        if (entry.host === null) {
            queueMicrotask(() => this.fail(id, "The output of the GUI of the native view \"" + name + "\" of the plugin \"" + plugin + "\" shows no window."));
            return;
        }

        const factory = this.factories.get(plugin + "." + name);
        if (factory === undefined) {
            queueMicrotask(() => this.fail(id, "The web module of the plugin \"" + plugin + "\" added no native view \"" + name + "\" with \"context.views.add\".", "notFound"));
            return;
        }

        Promise.resolve()
            .then(() => factory(this.createRequest(entry)))
            .then(
                (view) => this.made(entry, view),
                (error) => this.fail(id, "The native view \"" + name + "\" of the plugin \"" + plugin + "\" could not be made: " + (error.message || error), error.code),
            );
    }

    // Calls the view of a plugin, whose error fails the view with the reason and never ends the frame that called it.
    call(entry, method, work) {
        try {
            work(entry.view);
        } catch (error) {
            this.fail(entry.id, HaylenNativeViews.describeFailure(entry, method, error), error.code);
        }
    }

    // Lets a view go that its node released, so no node hears its failure.
    static release(entry, view) {
        try {
            view?.release?.();
        } catch (error) {
            console.error(HaylenNativeViews.describeFailure(entry, "release", error));
        }
    }

    static describeFailure(entry, method, error) {
        return "The native view \"" + entry.name + "\" of the plugin \"" + entry.plugin + "\" failed in \"" + method + "\": " + (error.message || error);
    }

    // A view that its node released while its factory ran leaves at once.
    made(entry, view) {
        if (this.views.get(entry.id) !== entry) {
            HaylenNativeViews.release(entry, view);
            return;
        }

        if (view === null || view === undefined) {
            this.fail(entry.id, "The factory of the native view \"" + entry.name + "\" of the plugin \"" + entry.plugin + "\" made no view and gave no reason.");
            return;
        }

        if (HaylenNativeViews.kModes[entry.mode] === "layered" && !(view.element instanceof HTMLElement)) {
            this.fail(entry.id, "The native view \"" + entry.name + "\" of the plugin \"" + entry.plugin + "\" gave no HTML element to show.");
            return;
        }

        entry.view = view;
        if (HaylenNativeViews.kModes[entry.mode] === "layered") {
            this.mount(entry);
        }

        // The node may have changed its parameters while the factory still ran, which made the view with the ones before.
        if (entry.late) {
            this.giveParams(entry);
        }

        this.tellVisible(entry);
        this.report(entry.id, HaylenNativeViews.kEvents.ready, { name: entry.stream === null ? "" : entry.stream.name });
    }

    // The box clips the view to the part of the window that it shows, and the wrapper inside it takes the transform, the rounded corners and the opacity of the node. A sentinel that Tab reaches lies on each side of the wrapper, so the Tab that leaves the controls of the view hands the focus back to the GUI, which moves it on from the node, and the Tab that comes from outside the page enters the view.
    mount(entry) {
        const box = entry.host.document.createElement("div");
        box.style.cssText = "position:absolute;left:0;top:0;width:0;height:0;overflow:hidden;pointer-events:none;visibility:hidden;";
        const wrapper = entry.host.document.createElement("div");
        wrapper.style.cssText = "position:absolute;left:0;top:0;overflow:hidden;transform-origin:0 0;";
        wrapper.style.pointerEvents = HaylenNativeViews.kInteractions[entry.interaction] === "none" ? "none" : "auto";
        const element = entry.view.element;
        element.style.width = "100%";
        element.style.height = "100%";
        element.style.boxSizing = "border-box";
        wrapper.id = HaylenNativeViews.wrapperId(entry.id);
        wrapper.appendChild(element);
        entry.before = this.createSentinel(entry, false);
        entry.after = this.createSentinel(entry, true);
        box.append(entry.before, wrapper, entry.after);
        entry.host.ensureLayer().appendChild(box);
        entry.box = box;
        entry.wrapper = wrapper;

        // The keys that the view takes stay with it, so the app does not hear what the person types into the view.
        for (const type of ["keydown", "keyup", "keypress"]) {
            wrapper.addEventListener(type, (event) => event.stopPropagation());
        }

        wrapper.addEventListener("focusin", () => this.report(entry.id, HaylenNativeViews.kEvents.focused));
        wrapper.addEventListener("focusout", (event) => {
            if (event.relatedTarget === entry.before || event.relatedTarget === entry.after) {
                entry.leaving = event.relatedTarget;
            } else if (!wrapper.contains(event.relatedTarget)) {
                this.report(entry.id, HaylenNativeViews.kEvents.blurred);
            }
        });

        if (HaylenNativeViews.kInteractions[entry.interaction] === "cooperative") {
            for (const type of ["pointerdown", "pointermove", "pointerup", "pointercancel"]) {
                wrapper.addEventListener(type, (event) => this.followDrag(entry, event), true);
            }
        }

        this.layout();
    }

    // The id of the wrapper of a view, which the element of its node in the mirror of the UI owns, so a screen reader reaches the elements of the view in the place of the node.
    static wrapperId(id) {
        return "haylen-native-view-" + id;
    }

    // A sentinel takes no room and shows nothing.
    createSentinel(entry, after) {
        const sentinel = entry.host.document.createElement("div");
        sentinel.tabIndex = 0;
        sentinel.style.cssText = "position:absolute;left:0;top:0;width:0;height:0;overflow:hidden;";
        sentinel.addEventListener("focus", (event) => this.reachSentinel(entry, sentinel, after, event.relatedTarget));
        return sentinel;
    }

    // The focus that leaves the controls of the view for a sentinel goes back to the canvas, and the GUI moves it on from the node of the view, while the focus that comes to a sentinel from outside the page enters the view, through the sentinel before it at its first control and through the one after it at its last one. The page or the frame that the focus leaves tells the move through the related target of one of the two events.
    reachSentinel(entry, sentinel, after, from) {
        const leaving = entry.leaving === sentinel || (from instanceof Node && entry.wrapper.contains(from));
        entry.leaving = null;
        if (!leaving) {
            this.enter(entry, after);
            return;
        }

        entry.host.canvas.focus({ preventScroll: true });
        this.report(entry.id, after ? HaylenNativeViews.kEvents.focusNext : HaylenNativeViews.kEvents.focusPrevious);
    }

    // The focus enters the view at its first or its last control, through the view when it takes the focus itself, or at the first or the last element of the view that Tab reaches, or the element itself.
    enter(entry, last) {
        const view = entry.view;
        if (view?.focus !== undefined) {
            this.call(entry, "focus", () => view.focus(last ? "last" : "first"));
            return;
        }

        const element = view?.element;
        if (!(element instanceof HTMLElement)) {
            return;
        }

        const reached = [element, ...element.querySelectorAll(HaylenNativeViews.kTabbable)].filter((node) => node.tabIndex >= 0 && !node.disabled && node.getClientRects().length > 0);
        const chosen = last ? reached.at(-1) : reached[0];
        (chosen ?? element).focus({ preventScroll: true });
    }

    // A drag that starts on a `cooperative` view and travels past the slop along an axis that an area of the GUI around the view drags goes to the GUI, which then hears the press from where it started.
    followDrag(entry, event) {
        const drag = entry.drag;
        if (event.type === "pointerdown") {
            entry.drag = { pointerId: event.pointerId, down: new entry.host.window.PointerEvent("pointerdown", event), x: event.clientX, y: event.clientY };
            return;
        }

        if (drag === null || drag.pointerId !== event.pointerId || entry.values === null) {
            return;
        }

        if (event.type !== "pointermove") {
            entry.drag = null;
            return;
        }

        const dx = Math.abs(event.clientX - drag.x);
        const dy = Math.abs(event.clientY - drag.y);
        if (Math.max(dx, dy) < HaylenNativeViews.kSlop) {
            return;
        }

        entry.drag = null;
        const [dragsHorizontally, dragsVertically] = [entry.values[21] !== 0, entry.values[22] !== 0];
        if (!(dx >= dy ? dragsHorizontally : dragsVertically)) {
            return;
        }

        const host = entry.host;
        host.handoff.setPointerCapture(event.pointerId);
        host.canvas.dispatchEvent(drag.down);
        host.canvas.dispatchEvent(new host.window.PointerEvent("pointermove", event));
    }

    update(id, values, regions) {
        const entry = this.views.get(id);
        if (entry !== undefined) {
            entry.pending = { values, regions };
        }
    }

    setParams(id, params) {
        const entry = this.views.get(id);
        if (entry !== undefined) {
            entry.params = JSON.parse(params);
            entry.late = entry.view === null;
            if (!entry.late) {
                this.giveParams(entry);
            }
        }
    }

    // A view that takes no parameters once it is made fails, since the app changed something that the view cannot show.
    giveParams(entry) {
        if (typeof entry.view.setParams !== "function") {
            this.fail(entry.id, "The view takes no parameters once it is made.");
            return;
        }

        this.call(entry, "setParams", (view) => view.setParams(entry.params));
    }

    // Tells the view that it hides or shows again, in every mode, since a view of the `stream` mode has no element that the page places.
    tellVisible(entry) {
        const shows = entry.values !== null && entry.values[HaylenNativeViews.kVisible] !== 0;
        if (entry.view !== null && entry.shown !== shows) {
            entry.shown = shows;
            this.call(entry, "setVisible", (view) => view.setVisible?.(shows));
        }
    }

    // The pointer, the keys and the text of a view of the `stream` mode, which the GUI takes over the picture of the view, with positions in framebuffer pixels from the top left of the view.
    pointer(id, phase, device, pointerId, x, y, button, scrollX, scrollY, precise, modifiers) {
        const event = { phase: HaylenNativeViews.kPointerPhases[phase], device: HaylenNativeViews.kPointerDevices[device], id: pointerId, x, y, button: HaylenNativeViews.kPointerButtons[button], scrollX, scrollY, precise, ...HaylenNativeViews.readModifiers(modifiers) };
        this.takeInput(id, "pointer", (view) => view.pointer?.(event));
    }

    key(id, key, down, repeat, modifiers) {
        const event = { key, down, repeat, ...HaylenNativeViews.readModifiers(modifiers) };
        this.takeInput(id, "key", (view) => view.key?.(event));
    }

    text(id, text) {
        this.takeInput(id, "text", (view) => view.text?.(text));
    }

    takeInput(id, method, work) {
        const entry = this.views.get(id);
        if (entry !== undefined && entry.view !== null) {
            this.call(entry, method, work);
        }
    }

    static readModifiers(bits) {
        return { shift: (bits & 1) !== 0, control: (bits & 2) !== 0, alt: (bits & 4) !== 0, super: (bits & 8) !== 0 };
    }

    focus(id, last) {
        const entry = this.views.get(id);
        if (entry !== undefined) {
            this.enter(entry, last);
        }
    }

    // The focus that the GUI moved off the node of a view goes back to the canvas, so the keys reach the app again.
    blur(id) {
        const entry = this.views.get(id);
        const wrapper = entry?.wrapper;
        if (wrapper !== null && wrapper !== undefined && wrapper.contains(wrapper.ownerDocument.activeElement)) {
            entry.host.canvas.focus({ preventScroll: true });
        }
    }

    release(id) {
        const entry = this.views.get(id);
        if (entry === undefined) {
            return;
        }

        this.views.delete(id);
        entry.box?.remove();
        for (const interceptor of entry.interceptors) {
            interceptor.remove();
        }

        if (entry.stream !== null) {
            this.giveBackStream(entry.plugin, entry.stream);
        }

        HaylenNativeViews.release(entry, entry.view);
        this.layout();
    }

    // In the Worker mode the overlay canvas shows the pictures that the worker draws into its own canvas, so the page canvas only shows them. An overlay of an output that shows no window lies in no document and shows nothing.
    openOverlay(id, output) {
        const host = this.findWindow(output);
        const canvas = (host?.document ?? document).createElement("canvas");
        canvas.style.cssText = "position:absolute;left:0;top:0;pointer-events:none;display:none;";
        const overlay = { canvas, host, values: null, pending: null, pictures: this.page.worker === null ? null : canvas.getContext("bitmaprenderer") };
        this.overlays.set(id, overlay);
        host?.ensureLayer().appendChild(canvas);
        return canvas;
    }

    // Ends every view and overlay with the layers that held them, once the runtime ended.
    releaseEvery() {
        for (const id of [...this.views.keys()]) {
            this.release(id);
        }

        for (const id of [...this.overlays.keys()]) {
            this.releaseOverlay(id);
        }

        for (const shown of this.windows.values()) {
            shown.remove();
        }

        this.windows.clear();
    }

    updateOverlay(id, x, y, width, height, layer, visible) {
        const overlay = this.overlays.get(id);
        if (overlay !== undefined) {
            overlay.pending = [x, y, width, height, layer, visible];
        }
    }

    releaseOverlay(id) {
        const overlay = this.overlays.get(id);
        if (overlay !== undefined) {
            this.overlays.delete(id);
            overlay.canvas.remove();
        }
    }

    // The worker of the Worker mode hands the places of one frame together, with the picture of each overlay that it drew.
    apply(views, overlays) {
        for (const [id, values, regions] of views) {
            this.update(id, values, regions);
        }

        for (const [id, x, y, width, height, layer, visible, picture] of overlays) {
            this.updateOverlay(id, x, y, width, height, layer, visible);
            const overlay = this.overlays.get(id);
            if (overlay !== undefined && picture !== null) {
                overlay.canvas.width = picture.width;
                overlay.canvas.height = picture.height;
                overlay.pictures.transferFromImageBitmap(picture);
            } else if (picture !== null) {
                picture.close();
            }
        }

        this.flush();
    }

    // The places of a frame apply together once the engine finished the frame, so the views move with the content of the GUI that the frame shows.
    flush() {
        let changed = false;
        for (const entry of this.views.values()) {
            if (entry.pending !== null) {
                entry.values = entry.pending.values;
                entry.regions = entry.pending.regions;
                entry.pending = null;
                this.tellVisible(entry);
                changed = true;
            }
        }

        for (const overlay of this.overlays.values()) {
            if (overlay.pending !== null) {
                overlay.values = overlay.pending;
                overlay.pending = null;
                changed = true;
            }
        }

        if (changed) {
            this.layout();
        }
    }

    // Lays out the views and the overlays of every window that shows them.
    layout() {
        for (const host of this.windows.values()) {
            if (!host.cover()) {
                continue;
            }

            const scale = host.scale();
            let shows = false;
            for (const entry of this.views.values()) {
                shows = (entry.host === host && this.place(entry, scale)) || shows;
            }

            for (const overlay of this.overlays.values()) {
                if (overlay.host === host) {
                    HaylenNativeViews.placeOverlay(overlay, scale);
                }
            }

            host.letPointerThrough(shows);
        }
    }

    // Places the view of one frame and tells whether it shows.
    place(entry, scale) {
        const values = entry.values;
        if (entry.box === null || values === null) {
            return false;
        }

        const [x, y, width, height, a, b, c, d, tx, ty, clipX, clipY, clipWidth, clipHeight, topLeft, topRight, bottomRight, bottomLeft, opacity, visible, layer, dragsHorizontally, dragsVertically] = values;
        const shows = visible !== 0;
        const box = entry.box;
        const wrapper = entry.wrapper;
        box.style.visibility = shows ? "visible" : "hidden";
        box.style.zIndex = String(2 * layer + 1);
        box.style.left = clipX / scale + "px";
        box.style.top = clipY / scale + "px";
        box.style.width = clipWidth / scale + "px";
        box.style.height = clipHeight / scale + "px";

        // The transform maps the page pixels of the wrapper onto the window: the node places the point at `x, y` of the window, before its transform, at the top left of the wrapper.
        const originX = (a * x + c * y + tx - clipX) / scale;
        const originY = (b * x + d * y + ty - clipY) / scale;
        wrapper.style.width = width / scale + "px";
        wrapper.style.height = height / scale + "px";
        wrapper.style.transform = `matrix(${a}, ${b}, ${c}, ${d}, ${originX}, ${originY})`;
        wrapper.style.borderRadius = [topLeft, topRight, bottomRight, bottomLeft].map((radius) => radius / scale + "px").join(" ");
        wrapper.style.opacity = String(opacity);

        // A `cooperative` view keeps the browser from panning along the axes that the GUI around it drags, so the GUI can take such a drag.
        if (HaylenNativeViews.kInteractions[entry.interaction] === "cooperative") {
            wrapper.style.touchAction = dragsHorizontally !== 0 && dragsVertically !== 0 ? "none" : dragsVertically !== 0 ? "pan-x pinch-zoom" : dragsHorizontally !== 0 ? "pan-y pinch-zoom" : "auto";
        }

        this.placeInterceptors(entry, scale, shows ? entry.regions.length / 4 : 0, 2 * layer + 2);
        return shows;
    }

    // The parts of a view that the GUI covers take the pointer for the GUI, over the view and under the views above it.
    placeInterceptors(entry, scale, count, zIndex) {
        const interceptors = entry.interceptors;
        while (interceptors.length > count) {
            interceptors.pop().remove();
        }

        while (interceptors.length < count) {
            interceptors.push(entry.host.addInterceptor());
        }

        const regions = entry.regions;
        for (let index = 0; index < count; ++index) {
            const style = interceptors[index].style;
            style.zIndex = String(zIndex);
            style.left = regions[4 * index] / scale + "px";
            style.top = regions[4 * index + 1] / scale + "px";
            style.width = regions[4 * index + 2] / scale + "px";
            style.height = regions[4 * index + 3] / scale + "px";
        }
    }

    // The overlay of a layer lies over the view of that layer and under the views above it.
    static placeOverlay(overlay, scale) {
        if (overlay.values === null) {
            return;
        }

        const [x, y, width, height, layer, visible] = overlay.values;
        const style = overlay.canvas.style;
        style.display = visible ? "block" : "none";
        style.zIndex = String(2 * layer + 2);
        style.left = x / scale + "px";
        style.top = y / scale + "px";
        style.width = width / scale + "px";
        style.height = height / scale + "px";
    }
}

// The native views of one window of the app, the page or the window of an output, whose layer covers the box of its canvas. With WebGL2 the layer of the page lies under its canvas, whose pointer the catcher under the views hands to the canvas, while the interceptors of the parts that the GUI covers lie in a layer over the canvas. The window of an output always lies over its canvas, since a GUI on an output shows a view of the `layered` mode only with the `overlays` stacking.
class HaylenNativeViewsWindow {
    constructor(output, opened, cutouts, layout) {
        this.output = output;
        this.window = opened.window;
        this.document = opened.window.document;
        this.canvas = opened.canvas;
        this.drawableWidth = opened.drawableWidth;
        this.cutouts = cutouts;
        this.layout = layout;
        this.layer = null;
        this.regions = null;
        this.catcher = null;
        this.handoff = null;
        this.following = new AbortController();
    }

    ensureLayer() {
        if (this.layer !== null) {
            return this.layer;
        }

        const canvas = this.canvas;
        const layer = this.document.createElement("div");
        layer.id = "haylen-native-views";
        layer.style.cssText = "position:fixed;left:0;top:0;width:0;height:0;overflow:hidden;pointer-events:none;";
        this.handoff = this.document.createElement("div");
        this.handoff.style.cssText = "position:absolute;left:0;top:0;width:0;height:0;pointer-events:auto;";
        this.forwardFrom(this.handoff);
        layer.appendChild(this.handoff);

        if (this.cutouts) {
            if (this.window.getComputedStyle(canvas).position === "static") {
                canvas.style.position = "relative";
            }

            canvas.style.zIndex = "1";
            layer.style.zIndex = "0";
            this.catcher = this.document.createElement("div");
            this.catcher.style.cssText = "position:absolute;inset:0;pointer-events:auto;touch-action:none;";
            this.forwardFrom(this.catcher);
            layer.appendChild(this.catcher);
            canvas.before(layer);
            this.regions = this.document.createElement("div");
            this.regions.id = "haylen-native-regions";
            this.regions.style.cssText = "position:fixed;left:0;top:0;width:0;height:0;overflow:hidden;pointer-events:none;z-index:1;";
            canvas.after(this.regions);
        } else {
            layer.style.zIndex = "1";
            canvas.after(layer);
        }

        this.layer = layer;
        this.window.addEventListener("resize", this.layout, { signal: this.following.signal });
        this.window.addEventListener("scroll", this.layout, { capture: true, signal: this.following.signal });
        return layer;
    }

    remove() {
        this.following.abort();
        this.layer?.remove();
        this.regions?.remove();
        this.letPointerThrough(false);
    }

    // Hands the pointer and the wheel that an element takes to the canvas, as if they landed on it, and keeps a press with the element until it ends.
    forwardFrom(element) {
        const forward = (event) => {
            if (event.type === "pointerdown") {
                element.setPointerCapture(event.pointerId);
                this.canvas.focus({ preventScroll: true });
            }

            if (event.type === "wheel") {
                event.preventDefault();
            }

            this.canvas.dispatchEvent(new event.constructor(event.type, event));
        };

        for (const type of HaylenNativeViews.kForwarded) {
            element.addEventListener(type, forward, { passive: false });
        }
    }

    // An element over a part of a view that the GUI covers, which takes the pointer for the GUI.
    addInterceptor() {
        const interceptor = this.document.createElement("div");
        interceptor.style.cssText = "position:absolute;pointer-events:auto;touch-action:none;";
        this.forwardFrom(interceptor);
        (this.regions ?? this.layer).appendChild(interceptor);
        return interceptor;
    }

    // Pixels of the document for one framebuffer pixel of the window.
    scale() {
        const width = this.canvas.getBoundingClientRect().width;
        const drawableWidth = this.drawableWidth();
        return width > 0 && drawableWidth > 0 ? drawableWidth / width : 1;
    }

    // Covers the box of the canvas with the layers, once they exist, and tells whether they do.
    cover() {
        if (this.layer === null) {
            return false;
        }

        const box = this.canvas.getBoundingClientRect();
        HaylenPage.coverBox(this.layer, box);
        if (this.regions !== null) {
            HaylenPage.coverBox(this.regions, box);
        }

        return true;
    }

    // With WebGL2 the canvas lies over the views, so it lets the pointer through to them while one shows, and the catcher under the views takes the rest.
    letPointerThrough(shows) {
        if (this.cutouts) {
            this.canvas.style.pointerEvents = shows ? "none" : "";
        }
    }
}

// WebXR on the page: whether the browser runs each immersive mode, the sessions that the person starts with a click, a tap or a key, their spaces, the images of their views and the animation frames of a session that play the frames of the engine while it shows. A session binds to the WebGL2 context of the window, whose views draw side by side into the framebuffer of its WebGL layer, or to the WebGPU device of the window through the binding of WebXR and WebGPU, whose views draw into the layers of the texture of its projection layer with the depth that the browser reprojects with. The browser asks the person before it starts a session, and the engine keeps sessions inside the window to its runtime `inline`.
class HaylenPageXr {
    static kModes = { immersiveVr: "immersive-vr", immersiveAr: "immersive-ar" };
    static kTargetKinds = { texture: 1, framebuffer: 2, cube: 3 };
    static kLayouts = { mono: "mono", sideBySide: "stereo-left-right", topAndBottom: "stereo-top-bottom" };
    static kColorFormats = { "rgba8unorm": 0, "rgba8unorm-srgb": 1, "bgra8unorm": 2, "rgba16float": 3 };
    static kDepthFormats = { none: 0, depth32Float: 3 };
    static kSpaces = { local: "local", localFloor: "local-floor", stage: "bounded-floor", unbounded: "unbounded", viewer: "viewer" };
    static kUntracked = ["bodyTracking", "faceTracking"];
    static kStates = { visible: "focused", "visible-blurred": "visible", hidden: "running" };
    static kViewFloats = 14;
    static kInputNumbers = 29;
    static kHandedness = { none: 0, left: 1, right: 2 };
    static kTargetRayModes = { gaze: 0, "tracked-pointer": 1, screen: 2, "transient-pointer": 3 };
    static kPlaneAlignments = { horizontal: 0, vertical: 1 };

    // The joints of a hand of WebXR in the order of the hand skeleton of XR, which starts with the palm that WebXR lacks.
    static kJoints = ["wrist", "thumb-metacarpal", "thumb-phalanx-proximal", "thumb-phalanx-distal", "thumb-tip", "index-finger-metacarpal", "index-finger-phalanx-proximal", "index-finger-phalanx-intermediate", "index-finger-phalanx-distal", "index-finger-tip", "middle-finger-metacarpal", "middle-finger-phalanx-proximal", "middle-finger-phalanx-intermediate", "middle-finger-phalanx-distal", "middle-finger-tip", "ring-finger-metacarpal", "ring-finger-phalanx-proximal", "ring-finger-phalanx-intermediate", "ring-finger-phalanx-distal", "ring-finger-tip", "pinky-finger-metacarpal", "pinky-finger-phalanx-proximal", "pinky-finger-phalanx-intermediate", "pinky-finger-phalanx-distal", "pinky-finger-tip"];

    // The kinds of the records of what the page tracks in a frame, as the engine reads them.
    static kRecords = { hand: 1, handLost: 2, plane: 3, planeLost: 4, mesh: 5, meshLost: 6, anchor: 7, anchorLost: 8, hits: 9 };

    // The entities that a hit test of WebXR finds, in the order of the bits of the kinds of the engine, which a browser does not find the depth of.
    static kEntityTypes = ["plane", "point", "mesh"];

    // The gap between the tips of the thumb and the index finger past which a hand does not pinch at all, in meters.
    static kPinchGap = 0.04;

    // The numbers of a location: whether its pose is tracked, its place and its turn.
    static kLocationNumbers = 8;

    // How far a mesh of the world moves, in meters, and turns, as the cosine of half the angle, before the page tells its pose again with everything the mesh holds.
    static kMeshStep = 0.01;
    static kMeshTurn = 0.99999;

    constructor(page) {
        this.page = page;
        this.sessions = new Map();
        this.failure = "";
        this.pluginFeatures = new Set();
        this.frameListeners = new Set();
    }

    // The web module of a plugin asks for features of WebXR, which the sessions that open from then on ask the browser for, as required features with `required` and as optional ones otherwise.
    addFeatures(plugin, names, options = {}) {
        const features = names.map((name) => ({ plugin, name, required: options.required === true }));
        features.forEach((feature) => this.pluginFeatures.add(feature));
        return new HaylenConnection(() => features.forEach((feature) => this.pluginFeatures.delete(feature)));
    }

    on(plugin, event, listener) {
        if (event !== "frame") {
            throw new Error("The XR of the page has no event \"" + event + "\" for the plugin \"" + plugin + "\". Listen to \"frame\".");
        }

        const entry = { plugin, listener };
        this.frameListeners.add(entry);
        return new HaylenConnection(() => this.frameListeners.delete(entry));
    }

    // Tells why the page runs no session of a mode, or nothing when the browser may run one.
    refusal(mode, api) {
        if (!Object.hasOwn(HaylenPageXr.kModes, mode)) {
            return "WebXR on the page runs only immersive sessions, while the runtime \"inline\" of the engine runs the sessions inside the window.";
        }

        if (!window.isSecureContext) {
            return "Browsers offer WebXR only to pages of a secure context, so serve the page over HTTPS or from localhost.";
        }

        if (!navigator.xr) {
            return "This browser has no WebXR.";
        }

        if (document.featurePolicy && !document.featurePolicy.allowsFeature("xr-spatial-tracking")) {
            return "The permissions policy of the page turns off \"xr-spatial-tracking\", which WebXR needs. Allow it on the frame that holds the page.";
        }

        if (api === "webGpu" && typeof XRGPUBinding === "undefined") {
            return "This browser draws WebXR through WebGPU only with the binding of WebXR and WebGPU, \"XRGPUBinding\", which it lacks. Start the app with WebGL2 to show it in a headset, or use a browser that has the binding.";
        }

        return null;
    }

    // A browser that runs the mode asks the person before the session starts, so the answer is a prompt.
    support(question, mode, api) {
        const refusal = this.refusal(mode, api);
        if (refusal !== null) {
            queueMicrotask(() => this.answer(question, "unsupported", refusal));
            return;
        }

        const type = HaylenPageXr.kModes[mode];
        navigator.xr.isSessionSupported(type).then(
            (supported) => this.answer(question, supported ? "prompt" : "unsupported", supported ? "" : "This device runs no \"" + type + "\" sessions of WebXR."),
            (error) => this.answer(question, error.name === "SecurityError" ? "denied" : "unsupported", "The browser did not tell whether it runs WebXR: " + error.message),
        );
    }

    answer(question, state, reason) {
        this.page.callEngine("haylen_web_xr_support", ["number", "string", "string"], [question, state, reason]);
    }

    // The space that the app asks for is a required feature, and every other space is optional, so the app locates each space that the browser grants.
    open(id, mode, space, required, optional, context, api) {
        const refusal = this.refusal(mode, api);
        if (refusal !== null) {
            queueMicrotask(() => this.report(id, "unsupported", "ended", refusal));
            return;
        }

        const untracked = HaylenPageXr.kUntracked.find((name) => required.split(",").includes(name));
        if (untracked !== undefined) {
            queueMicrotask(() => this.report(id, "unsupported", "ended", "The session requires the feature \"" + untracked + "\", which WebXR does not give apps. Ask for it as an optional feature to run without it."));
            return;
        }

        if (navigator.userActivation && !navigator.userActivation.isActive) {
            queueMicrotask(() => this.report(id, "denied", "ended", "Browsers start a session of WebXR only right after a click, a tap or a key of the person. Ask for the session when the person presses a button."));
            return;
        }

        const entry = { session: null, context, api, binding: null, layer: null, colorFormat: "", composition: [], nextLayer: 1, inputs: new Map(), nextInput: 1, lingering: [], left: [], space, spaces: new Map(), names: new Map(), viewScale: 1, depthNear: 0, depthFar: 0, frame: null, pose: null, time: 0, held: false, closing: false, released: false, ended: false, hands: new Set(), planes: new Map(), meshes: new Map(), anchors: new Map(), hitTests: new Map(), located: new Map(), nextTracked: 1, tracking: [], labels: [] };
        this.sessions.set(id, entry);
        const type = HaylenPageXr.kSpaces[space];
        const others = Object.values(HaylenPageXr.kSpaces).filter((other) => other !== type);
        const binding = api === "webGpu" ? ["webgpu"] : [];
        const plugins = (needed) => [...this.pluginFeatures].filter((feature) => feature.required === needed).map((feature) => feature.name);
        const options = { requiredFeatures: [type, ...binding, ...HaylenPageXr.features(required), ...plugins(true)], optionalFeatures: [...others, "layers", ...HaylenPageXr.features(optional), ...plugins(false)] };
        navigator.xr.requestSession(HaylenPageXr.kModes[mode], options).then(
            (session) => this.start(id, entry, session),
            (error) => this.refuse(id, error),
        );
    }

    // The features of WebXR take the words of the names of the engine with dashes, such as `handTracking` for `hand-tracking`, a space takes its name in WebXR, such as `stage` for `bounded-floor`, and those that no browser tracks for an app stay out.
    static features(line) {
        if (line === "") {
            return [];
        }

        const names = line.split(",").filter((name) => !HaylenPageXr.kUntracked.includes(name));
        return names.map((name) => HaylenPageXr.kSpaces[name] ?? name.replace(/[A-Z]/g, (letter) => "-" + letter.toLowerCase()));
    }

    async start(id, entry, session) {
        entry.session = session;
        session.addEventListener("end", () => this.ended(id, entry));
        if (entry.released || entry.closing) {
            this.end(id, entry);
            return;
        }

        try {
            await this.bind(entry, session);
            for (const [name, type] of Object.entries(HaylenPageXr.kSpaces)) {
                entry.spaces.set(name, await HaylenPageXr.referenceSpace(session, type));
            }
        } catch (error) {
            this.refuse(id, error);
            this.end(id, entry);
            return;
        }

        session.addEventListener("visibilitychange", () => this.followVisibility(id, entry));
        HaylenPageXr.followInputs(entry, session);
        this.report(id, "stateChanged", "ready", "");
        this.followVisibility(id, entry);
        this.followBounds(id, entry);
        session.requestAnimationFrame((time, frame) => this.play(entry, time, frame));
    }

    // The engine draws its own depth and smooths its own edges, so the images of WebGL take neither, while the projection layer of WebGPU keeps a depth for the reprojection of the browser. WebGL draws into a projection layer of its binding where the browser granted the feature `layers`, which composition layers need, and into the framebuffer of the WebGL layer elsewhere.
    async bind(entry, session) {
        if (entry.api !== "webGpu") {
            await entry.context.makeXRCompatible();
            if (HaylenPageXr.hasGlLayers(session)) {
                entry.binding = new XRWebGLBinding(session, entry.context);
                entry.layer = entry.binding.createProjectionLayer({ textureType: "texture", colorFormat: entry.context.RGBA8, depthFormat: 0 });
                session.updateRenderState({ layers: [entry.layer] });
                return;
            }

            session.updateRenderState({ baseLayer: new XRWebGLLayer(session, entry.context, { antialias: false, depth: false, stencil: false }) });
            return;
        }

        const device = HaylenPageXr.gpuDevice();
        entry.binding = new XRGPUBinding(session, device);
        entry.colorFormat = entry.binding.getPreferredColorFormat();
        entry.layer = entry.binding.createProjectionLayer({ colorFormat: entry.colorFormat, depthStencilFormat: "depth32float" });
        session.updateRenderState({ layers: [entry.layer] });
    }

    static hasGlLayers(session) {
        return typeof XRWebGLBinding !== "undefined" && typeof XRWebGLBinding.prototype.createProjectionLayer === "function" && session.enabledFeatures?.includes("layers") === true;
    }

    // The WebGPU device of the app is the one that configured the canvas of the window.
    static gpuDevice() {
        const configuration = Module.canvas.getContext("webgpu").getConfiguration();
        if (!configuration) {
            throw new Error("The canvas of the window has no WebGPU device yet.");
        }

        return configuration.device;
    }

    // A space that the browser does not grant is absent, and the session locates it as such.
    static async referenceSpace(session, type) {
        try {
            return await session.requestReferenceSpace(type);
        } catch (error) {
            if (error.name !== "NotSupportedError") {
                throw error;
            }

            return null;
        }
    }

    // A session that shows plays every frame of the engine from its animation frames, which the page of a headset may be the only source of, and a hidden one gives the frames back to the page.
    followVisibility(id, entry) {
        const visibility = entry.session.visibilityState;
        this.report(id, "stateChanged", HaylenPageXr.kStates[visibility], "");
        this.hold(entry, visibility !== "hidden");
    }

    hold(entry, held) {
        if (entry.held === held) {
            return;
        }

        entry.held = held;
        this.page.callEngine("haylen_web_xr_hold_frames", ["number"], [held ? 1 : 0]);
    }

    play(entry, time, frame) {
        if (entry.ended) {
            return;
        }

        entry.session.requestAnimationFrame((next, nextFrame) => this.play(entry, next, nextFrame));
        if (!entry.held) {
            return;
        }

        entry.frame = frame;
        entry.time = time;
        const space = entry.spaces.get(entry.space);
        for (const { plugin, listener } of this.frameListeners) {
            try {
                listener({ session: entry.session, frame, space });
            } catch (error) {
                console.error("The web module of the plugin \"" + plugin + "\" failed in a frame of WebXR: " + error.message);
            }
        }

        this.page.callEngine("haylen_web_xr_play_frame", [], []);
        entry.frame = null;
        entry.pose = null;
    }

    // Writes the views of the frame in the space of the session as the engine reads them, and answers -1 outside an animation frame of the session.
    views(id, values) {
        const entry = this.sessions.get(id);
        if (entry === undefined || entry.frame === null) {
            return -1;
        }

        const pose = entry.frame.getViewerPose(entry.spaces.get(entry.space));
        entry.pose = pose ?? null;
        if (!pose) {
            return 0;
        }

        const count = Math.min(pose.views.length, values.length / HaylenPageXr.kViewFloats);
        for (let index = 0; index < count; index++) {
            const view = pose.views[index];
            view.requestViewportScale?.(entry.viewScale);
            const offset = index * HaylenPageXr.kViewFloats;
            HaylenPageXr.writePose(values, offset, view.transform);
            HaylenPageXr.writeFieldOfView(values, offset + 7, view.projectionMatrix);
            const viewport = HaylenPageXr.viewport(entry, view);
            values[offset + 11] = viewport.width;
            values[offset + 12] = viewport.height;
            values[offset + 13] = view.recommendedViewportScale ?? 1;
        }

        return count;
    }

    // Each source takes a number while the browser lists it. The select and the squeeze of a source without buttons, such as the gaze or a tap on the screen, come only as events, and a press that starts and ends between two frames still reaches one frame, also when its source leaves with it, as a tap on the screen does.
    static followInputs(entry, session) {
        const press = (action, down) => (event) => {
            const input = HaylenPageXr.input(entry, event.inputSource);
            input[action] = down;
            input[action + "Seen"] ||= down;
        };
        for (const action of ["select", "squeeze"]) {
            session.addEventListener(action + "start", press(action, true));
            session.addEventListener(action + "end", press(action, false));
        }

        session.addEventListener("inputsourceschange", (event) => {
            for (const source of event.removed) {
                const input = entry.inputs.get(source);
                entry.inputs.delete(source);
                if (input?.selectSeen || input?.squeezeSeen) {
                    entry.lingering.push(input);
                }
            }
        });
    }

    static input(entry, source) {
        let input = entry.inputs.get(source);
        if (input === undefined) {
            input = { number: entry.nextInput++, source, select: false, squeeze: false, selectSeen: false, squeezeSeen: false, last: new Float64Array(HaylenPageXr.kInputNumbers) };
            input.last.set([input.number, HaylenPageXr.kHandedness[source.handedness] ?? 0, HaylenPageXr.kTargetRayModes[source.targetRayMode] ?? 0]);
            input.last[10] = 1;
            input.last[19] = 1;
            input.last[28] = source.hand ? 1 : 0;
            entry.inputs.set(source, input);
        }

        return input;
    }

    // Writes the sources of input of the frame in the space of the session, with the buttons and axes of the standard mapping of XR controllers, whose axes the engine reads with y up, and answers -1 outside an animation frame.
    inputs(id, values) {
        const entry = this.sessions.get(id);
        if (entry === undefined || entry.frame === null) {
            return -1;
        }

        const base = entry.spaces.get(entry.space);
        const capacity = values.length / HaylenPageXr.kInputNumbers;
        let count = 0;
        for (const source of entry.session.inputSources) {
            if (count === capacity) {
                break;
            }

            const input = HaylenPageXr.input(entry, source);
            HaylenPageXr.writeInput(input, entry.frame, base);
            values.set(input.last, count * HaylenPageXr.kInputNumbers);
            count++;
        }

        entry.left = entry.lingering.splice(0);
        for (const input of entry.left) {
            if (count < capacity) {
                HaylenPageXr.writePresses(input, input.last);
                values.set(input.last, count * HaylenPageXr.kInputNumbers);
                count++;
            }
        }

        return count;
    }

    static writeInput(input, frame, base) {
        const source = input.source;
        const values = input.last;
        const aim = frame.getPose(source.targetRaySpace, base);
        const grip = source.gripSpace ? frame.getPose(source.gripSpace, base) : null;
        values.fill(0, 20, 28);
        HaylenPageXr.writeLocation(values, 3, aim);
        values[11] = source.gripSpace ? 1 : 0;
        if (source.gripSpace) {
            HaylenPageXr.writeLocation(values, 12, grip);
        } else {
            values.copyWithin(12, 3, 3 + HaylenPageXr.kLocationNumbers);
        }

        const gamepad = source.gamepad?.mapping === "xr-standard" ? source.gamepad : null;
        if (gamepad !== null) {
            const buttons = gamepad.buttons;
            values[20] = buttons[0]?.value ?? 0;
            values[21] = buttons[1]?.value ?? 0;
            values[22] = gamepad.axes[2] ?? 0;
            values[23] = -(gamepad.axes[3] ?? 0);
            values[24] = gamepad.axes[0] ?? 0;
            values[25] = -(gamepad.axes[1] ?? 0);
            for (let index = 0; index < Math.min(buttons.length, 6); index++) {
                values[26] += buttons[index].pressed ? 1 << index : 0;
                values[27] += buttons[index].touched ? 1 << index : 0;
            }
        }

        HaylenPageXr.writePresses(input, values);
    }

    // The select and the squeeze that the browser reports as events press the trigger and the squeeze, for the frame that reads them at least.
    static writePresses(input, values) {
        if (input.select || input.selectSeen) {
            values[20] = 1;
            values[26] |= 1;
        }

        if (input.squeeze || input.squeezeSeen) {
            values[21] = 1;
            values[26] |= 2;
        }

        input.selectSeen = false;
        input.squeezeSeen = false;
    }

    // A location is whether its pose is tracked and the pose, where a pose that the browser lacks keeps the one written last and is not tracked.
    static writeLocation(values, offset, pose) {
        if (!pose) {
            values[offset] = 0;
            return;
        }

        values[offset] = pose.emulatedPosition ? 0 : 1;
        HaylenPageXr.writePose(values, offset + 1, pose.transform);
    }

    inputProfile(id, number) {
        const input = this.findInput(id, number);
        return input?.source.profiles?.[0] ?? "";
    }

    findInput(id, number) {
        const entry = this.sessions.get(id);
        if (entry === undefined) {
            return undefined;
        }

        for (const input of [...entry.inputs.values(), ...entry.left]) {
            if (input.number === number) {
                return input;
            }
        }

        return undefined;
    }

    // Answers 1 once the motor runs, 0 for a source without a motor and -1 for a source that left.
    pulse(id, number, strength, milliseconds) {
        const input = this.findInput(id, number);
        if (input === undefined) {
            return -1;
        }

        const gamepad = input.source.gamepad;
        const actuator = gamepad?.hapticActuators?.[0];
        if (actuator && typeof actuator.pulse === "function") {
            actuator.pulse(strength, milliseconds).catch((error) => console.warn("The controller did not run its motor: " + error.message));
            return 1;
        }

        if (gamepad?.vibrationActuator && typeof gamepad.vibrationActuator.playEffect === "function") {
            gamepad.vibrationActuator.playEffect("dual-rumble", { duration: milliseconds, strongMagnitude: strength, weakMagnitude: strength }).catch((error) => console.warn("The controller did not run its motor: " + error.message));
            return 1;
        }

        return 0;
    }

    static viewport(entry, view) {
        if (entry.binding === null) {
            return entry.session.renderState.baseLayer.getViewport(view);
        }

        return entry.binding.getViewSubImage(entry.layer, view).viewport;
    }

    // The image of a view in the frame that plays, with its viewport from the top left, or nothing outside an animation frame of the session. The views of WebGL share the framebuffer of the WebGL layer or take the textures of the projection layer, whose viewports count from the bottom left.
    target(id, index) {
        const entry = this.sessions.get(id);
        if (entry === undefined || entry.frame === null || entry.pose === null || index >= entry.pose.views.length) {
            return null;
        }

        const view = entry.pose.views[index];
        if (entry.binding === null) {
            const layer = entry.session.renderState.baseLayer;
            const viewport = layer.getViewport(view);
            const height = layer.framebufferHeight;
            const area = [viewport.x, height - viewport.y - viewport.height, viewport.width, viewport.height];
            return { kind: HaylenPageXr.kTargetKinds.framebuffer, color: layer.framebuffer, depth: null, colorFormat: HaylenPageXr.kColorFormats["rgba8unorm"], depthFormat: HaylenPageXr.kDepthFormats.none, width: layer.framebufferWidth, height, layer: 0, layers: 1, viewport: area };
        }

        if (entry.api !== "webGpu") {
            const image = entry.binding.getViewSubImage(entry.layer, view);
            const viewport = image.viewport;
            const height = image.colorTextureHeight;
            const area = [viewport.x, height - viewport.y - viewport.height, viewport.width, viewport.height];
            return { kind: HaylenPageXr.kTargetKinds.texture, color: image.colorTexture, depth: null, colorFormat: HaylenPageXr.kColorFormats["rgba8unorm"], depthFormat: HaylenPageXr.kDepthFormats.none, width: image.colorTextureWidth, height, layer: image.imageIndex ?? 0, layers: entry.layer.textureArrayLength ?? 1, viewport: area };
        }

        const image = entry.binding.getViewSubImage(entry.layer, view);
        const viewport = image.viewport;
        const texture = image.colorTexture;
        const layer = image.getViewDescriptor().baseArrayLayer ?? 0;
        const area = [viewport.x, viewport.y, viewport.width, viewport.height];
        return { kind: HaylenPageXr.kTargetKinds.texture, color: texture, depth: image.depthStencilTexture, colorFormat: HaylenPageXr.kColorFormats[entry.colorFormat], depthFormat: HaylenPageXr.kDepthFormats.depth32Float, width: texture.width, height: texture.height, layer, layers: texture.depthOrArrayLayers, viewport: area };
    }

    // Makes a composition layer of the binding in the space of the session that the app names over the projection layer and the layers before it, and answers its number, 0 for a session without the binding of layers or a layer that WebXR does not compose, -1 for a space that the session did not grant and -2 for a layer that the browser refused, whose sentence `failure` keeps.
    addLayer(id, kind, layout, spaceName, values, pixelWidth, pixelHeight) {
        const entry = this.sessions.get(id);
        if (entry === undefined || entry.binding === null) {
            return 0;
        }

        const space = entry.spaces.get(spaceName);
        if (!space) {
            return -1;
        }

        // WebXR lays an equirect and a cube around the room alone, so the engine draws those that follow the head into its views.
        if (spaceName === "viewer" && (kind === "equirect" || kind === "cube")) {
            return 0;
        }

        const init = { space, layout: HaylenPageXr.kLayouts[layout], viewPixelWidth: layout === "sideBySide" ? pixelWidth / 2 : pixelWidth, viewPixelHeight: layout === "topAndBottom" ? pixelHeight / 2 : pixelHeight };
        if (entry.api === "webGpu") {
            init.colorFormat = entry.colorFormat;
        } else {
            init.textureType = "texture";
            init.colorFormat = entry.context.RGBA8;
        }

        let layer = null;
        try {
            layer = HaylenPageXr.createLayer(entry.binding, kind, init, values);
        } catch (error) {
            this.failure = error.message;
            return -2;
        }

        const number = entry.nextLayer++;
        entry.composition.push({ number, kind, layout, layer });
        HaylenPageXr.applyLayers(entry);
        return number;
    }

    // The values hold the pose and then the sizes and angles of each kind, in the order of the engine.
    static createLayer(binding, kind, init, values) {
        const orientation = new DOMPointReadOnly(values[3], values[4], values[5], values[6]);
        const transform = new XRRigidTransform(new DOMPointReadOnly(values[0], values[1], values[2], 1), orientation);
        switch (kind) {
        case "quad":
            return binding.createQuadLayer({ ...init, transform, width: values[7], height: values[8] });
        case "cylinder":
            return binding.createCylinderLayer({ ...init, transform, radius: values[9], centralAngle: values[10], aspectRatio: values[11] });
        case "equirect":
            return binding.createEquirectLayer({ ...init, transform, radius: values[9], centralHorizontalAngle: values[12], upperVerticalAngle: values[13], lowerVerticalAngle: values[14] });
        default:
            return binding.createCubeLayer({ ...init, orientation });
        }
    }

    // A session that ends refuses every state of its frames, and its layers leave with it.
    static takesState(entry) {
        return entry.session !== null && !entry.closing && !entry.ended;
    }

    static applyLayers(entry) {
        if (!HaylenPageXr.takesState(entry)) {
            return;
        }

        entry.session.updateRenderState({ layers: [entry.layer, ...entry.composition.map((item) => item.layer)] });
    }

    // Moves a layer and sizes its shape, and answers 0 for a layer that the session does not hold.
    updateLayer(id, number, values) {
        const item = this.sessions.get(id)?.composition.find((entry) => entry.number === number);
        if (item === undefined) {
            return 0;
        }

        const layer = item.layer;
        const orientation = new DOMPointReadOnly(values[3], values[4], values[5], values[6]);
        if (item.kind === "cube") {
            layer.orientation = orientation;
            return 1;
        }

        layer.transform = new XRRigidTransform(new DOMPointReadOnly(values[0], values[1], values[2], 1), orientation);
        if (item.kind === "quad") {
            layer.width = values[7];
            layer.height = values[8];
        } else if (item.kind === "cylinder") {
            layer.radius = values[9];
            layer.centralAngle = values[10];
            layer.aspectRatio = values[11];
        } else {
            layer.radius = values[9];
            layer.centralHorizontalAngle = values[12];
            layer.upperVerticalAngle = values[13];
            layer.lowerVerticalAngle = values[14];
        }

        return 1;
    }

    // The image of a layer in the frame that plays, the whole image of both eyes of a stereo layout, or a face of a cube, or nothing outside an animation frame of the session.
    layerTarget(id, number, face) {
        const entry = this.sessions.get(id);
        const item = entry?.composition.find((candidate) => candidate.number === number);
        if (item === undefined || entry.frame === null || entry.pose === null) {
            return null;
        }

        const eye = item.layout === "mono" ? "none" : "left";
        const image = entry.binding.getSubImage(item.layer, entry.frame, eye);
        const cube = item.kind === "cube";
        const kind = cube ? HaylenPageXr.kTargetKinds.cube : HaylenPageXr.kTargetKinds.texture;
        if (entry.api !== "webGpu") {
            const width = image.colorTextureWidth;
            const height = image.colorTextureHeight;
            return { kind, color: image.colorTexture, depth: null, colorFormat: HaylenPageXr.kColorFormats["rgba8unorm"], depthFormat: HaylenPageXr.kDepthFormats.none, width, height, layer: cube ? face : (image.imageIndex ?? 0), layers: cube ? 6 : 1, viewport: [0, 0, width, height] };
        }

        const texture = image.colorTexture;
        const layer = cube ? face : (image.getViewDescriptor().baseArrayLayer ?? 0);
        return { kind, color: texture, depth: null, colorFormat: HaylenPageXr.kColorFormats[entry.colorFormat], depthFormat: HaylenPageXr.kDepthFormats.none, width: texture.width, height: texture.height, layer, layers: texture.depthOrArrayLayers, viewport: [0, 0, texture.width, texture.height] };
    }

    // Takes a layer out of the session and destroys it, and answers 0 for a layer that the session does not hold.
    removeLayer(id, number) {
        const entry = this.sessions.get(id);
        const index = entry?.composition.findIndex((item) => item.number === number) ?? -1;
        if (index < 0) {
            return 0;
        }

        const [item] = entry.composition.splice(index, 1);
        HaylenPageXr.applyLayers(entry);
        item.layer.destroy();
        return 1;
    }

    // The names of the module that the framebuffers and the textures of a session took, which the engine side gives and lets go.
    names(id) {
        return this.sessions.get(id)?.names ?? new Map();
    }

    static writePose(values, offset, transform) {
        values.set([transform.position.x, transform.position.y, transform.position.z, transform.orientation.x, transform.orientation.y, transform.orientation.z, transform.orientation.w], offset);
    }

    // The angles of the four edges of the view, which the projection of the browser holds as the tangents over its near distance.
    static writeFieldOfView(values, offset, projection) {
        values[offset] = Math.atan((projection[8] - 1) / projection[0]);
        values[offset + 1] = Math.atan((projection[8] + 1) / projection[0]);
        values[offset + 2] = Math.atan((projection[9] + 1) / projection[5]);
        values[offset + 3] = Math.atan((projection[9] - 1) / projection[5]);
    }

    time(id) {
        const entry = this.sessions.get(id);
        return entry === undefined ? 0 : entry.time;
    }

    // Gathers what the session tracks in the frame as records of numbers, each starting with its kind, and answers how many numbers they hold, or -1 outside an animation frame. Hands, planes, anchors and the hits of hit tests tell their poses in every frame, while a mesh, which holds much more, comes again only when the browser changed it or it moved.
    trackingSize(id) {
        const entry = this.sessions.get(id);
        if (entry === undefined || entry.frame === null) {
            return -1;
        }

        entry.tracking.length = 0;
        entry.labels.length = 0;
        const base = entry.spaces.get(entry.space);
        HaylenPageXr.trackHands(entry, entry.frame, base);
        HaylenPageXr.trackPlanes(entry, entry.frame, base);
        HaylenPageXr.trackMeshes(entry, entry.frame, base);
        HaylenPageXr.trackAnchors(entry, entry.frame, base);
        HaylenPageXr.trackHits(entry, entry.frame, base);
        return entry.tracking.length;
    }

    readTracking(id, values) {
        const entry = this.sessions.get(id);
        if (entry !== undefined) {
            values.set(entry.tracking);
        }
    }

    label(id, index) {
        return this.sessions.get(id)?.labels[index] ?? "";
    }

    // The labels of WebXR take dashes, such as `global-mesh`, which the engine writes in camelCase.
    static labelOf(entry, name) {
        if (!name) {
            return -1;
        }

        entry.labels.push(name.replace(/-([a-z])/g, (dash, letter) => letter.toUpperCase()));
        return entry.labels.length - 1;
    }

    static newLocation() {
        return new Float64Array([0, 0, 0, 0, 0, 0, 0, 1]);
    }

    // Appends the location of a pose that the browser knows to the records of what the session tracks.
    static pushLocation(values, pose) {
        const { position, orientation } = pose.transform;
        values.push(pose.emulatedPosition ? 0 : 1, position.x, position.y, position.z, orientation.x, orientation.y, orientation.z, orientation.w);
    }

    // The palm, which WebXR lacks, lies halfway along the metacarpal of the middle finger with its turn, and a hand pinches fully once the tips of the thumb and the index finger touch, and not at all once they stand apart by `kPinchGap`.
    static trackHands(entry, frame, base) {
        const seen = new Set();
        for (const source of entry.session.inputSources) {
            if (!source.hand || !frame.getJointPose || seen.has(source.handedness)) {
                continue;
            }

            const joints = HaylenPageXr.kJoints.map((name) => frame.getJointPose(source.hand.get(name), base));
            if (joints.some((joint) => !joint)) {
                continue;
            }

            seen.add(source.handedness);
            const values = entry.tracking;
            values.push(HaylenPageXr.kRecords.hand, HaylenPageXr.kHandedness[source.handedness]);
            const [thumb, index] = [joints[4], joints[9]];
            const gap = Math.hypot(thumb.transform.position.x - index.transform.position.x, thumb.transform.position.y - index.transform.position.y, thumb.transform.position.z - index.transform.position.z) - thumb.radius - index.radius;
            values.push(Math.min(Math.max(1 - gap / HaylenPageXr.kPinchGap, 0), 1));
            const aim = HaylenPageXr.input(entry, source).last.subarray(3, 3 + HaylenPageXr.kLocationNumbers);
            HaylenPageXr.writeLocation(aim, 0, frame.getPose(source.targetRaySpace, base));
            values.push(...aim);
            const [metacarpal, proximal] = [joints[10].transform, joints[11].transform];
            const palm = { emulatedPosition: false, transform: { position: { x: (metacarpal.position.x + proximal.position.x) / 2, y: (metacarpal.position.y + proximal.position.y) / 2, z: (metacarpal.position.z + proximal.position.z) / 2 }, orientation: metacarpal.orientation } };
            HaylenPageXr.pushLocation(values, palm);
            values.push(joints[10].radius);
            for (const joint of joints) {
                HaylenPageXr.pushLocation(values, joint);
                values.push(joint.radius);
            }
        }

        for (const handedness of entry.hands) {
            if (!seen.has(handedness)) {
                entry.tracking.push(HaylenPageXr.kRecords.handLost, HaylenPageXr.kHandedness[handedness]);
            }
        }

        entry.hands = seen;
    }

    static trackPlanes(entry, frame, base) {
        const detected = frame.detectedPlanes ?? new Set();
        for (const [plane, key] of entry.planes) {
            if (!detected.has(plane)) {
                entry.planes.delete(plane);
                entry.tracking.push(HaylenPageXr.kRecords.planeLost, key);
            }
        }

        for (const plane of detected) {
            const pose = frame.getPose(plane.planeSpace, base);
            if (!pose || plane.polygon.length < 3) {
                continue;
            }

            if (!entry.planes.has(plane)) {
                entry.planes.set(plane, entry.nextTracked++);
            }

            const values = entry.tracking;
            values.push(HaylenPageXr.kRecords.plane, entry.planes.get(plane));
            HaylenPageXr.pushLocation(values, pose);
            values.push(HaylenPageXr.kPlaneAlignments[plane.orientation] ?? 2, HaylenPageXr.labelOf(entry, plane.semanticLabel), plane.polygon.length);
            for (const point of plane.polygon) {
                values.push(point.x, point.z);
            }
        }
    }

    // Whether a pose left the location that the page told last by more than the unrest of the tracking, such as once the person centers the space of the session again.
    static hasMoved(location, { position, orientation }) {
        const distance = Math.hypot(position.x - location[1], position.y - location[2], position.z - location[3]);
        const turn = Math.abs(orientation.x * location[4] + orientation.y * location[5] + orientation.z * location[6] + orientation.w * location[7]);
        return distance > HaylenPageXr.kMeshStep || turn < HaylenPageXr.kMeshTurn;
    }

    static trackMeshes(entry, frame, base) {
        const detected = frame.detectedMeshes ?? new Set();
        for (const [mesh, known] of entry.meshes) {
            if (!detected.has(mesh)) {
                entry.meshes.delete(mesh);
                entry.tracking.push(HaylenPageXr.kRecords.meshLost, known.key);
            }
        }

        for (const mesh of detected) {
            const known = entry.meshes.get(mesh) ?? { key: entry.nextTracked++, changed: -1, location: HaylenPageXr.newLocation() };
            const pose = frame.getPose(mesh.meshSpace, base);
            if (!pose || (known.changed === mesh.lastChangedTime && !HaylenPageXr.hasMoved(known.location, pose.transform))) {
                continue;
            }

            known.changed = mesh.lastChangedTime;
            entry.meshes.set(mesh, known);
            HaylenPageXr.writeLocation(known.location, 0, pose);
            const values = entry.tracking;
            values.push(HaylenPageXr.kRecords.mesh, known.key, ...known.location);
            values.push(HaylenPageXr.labelOf(entry, mesh.semanticLabel), mesh.vertices.length / 3, mesh.indices.length);
            for (const value of mesh.vertices) {
                values.push(value);
            }

            for (const value of mesh.indices) {
                values.push(value);
            }
        }
    }

    // An anchor tells its pose once the browser made it, and leaves once the browser lost it for good or could not make it.
    static trackAnchors(entry, frame, base) {
        for (const [key, kept] of entry.anchors) {
            if (kept.failed || (kept.anchor && !frame.trackedAnchors?.has(kept.anchor))) {
                entry.anchors.delete(key);
                entry.tracking.push(HaylenPageXr.kRecords.anchorLost, key);
                continue;
            }

            if (kept.anchor) {
                HaylenPageXr.writeLocation(kept.location, 0, frame.getPose(kept.anchor.anchorSpace, base));
                entry.tracking.push(HaylenPageXr.kRecords.anchor, key, ...kept.location);
            }
        }
    }

    // A hit test tells its hits once the browser started it, each with its distance from the origin of the ray, which lies in the space of the ray as that space stands in the frame. A ray whose space the browser lost meets nothing.
    static trackHits(entry, frame, base) {
        for (const [key, kept] of entry.hitTests) {
            if (!kept.source) {
                continue;
            }

            const values = entry.tracking;
            values.push(HaylenPageXr.kRecords.hits, key, 0);
            const count = values.length - 1;
            const start = frame.getPose(kept.space, base);
            if (!start) {
                continue;
            }

            const matrix = start.transform.matrix;
            const [x, y, z] = kept.origin;
            const origin = [0, 1, 2].map((row) => matrix[row] * x + matrix[4 + row] * y + matrix[8 + row] * z + matrix[12 + row]);
            for (const result of frame.getHitTestResults(kept.source)) {
                const pose = result.getPose(base);
                if (!pose) {
                    continue;
                }

                const { position } = pose.transform;
                values[count] += 1;
                HaylenPageXr.pushLocation(values, pose);
                values.push(Math.hypot(position.x - origin[0], position.y - origin[1], position.z - origin[2]));
            }
        }
    }

    // Answers the number of the hit test, 0 for a session without the feature `hit-test` or a ray that meets none of the entities that a browser finds and -1 outside an animation frame.
    addHitTest(id, space, values, kinds) {
        const entry = this.sessions.get(id);
        if (entry === undefined || entry.frame === null) {
            return -1;
        }

        const entityTypes = HaylenPageXr.kEntityTypes.filter((type, bit) => (kinds & (1 << bit)) !== 0);
        const origin = entry.spaces.get(space);
        if (!entry.session.requestHitTestSource || entityTypes.length === 0 || !origin) {
            return 0;
        }

        const key = entry.nextTracked++;
        const kept = { source: null, space: origin, origin: [values[0], values[1], values[2]] };
        entry.hitTests.set(key, kept);
        const offsetRay = new XRRay(new DOMPointReadOnly(values[0], values[1], values[2], 1), new DOMPointReadOnly(values[3], values[4], values[5], 0));
        entry.session.requestHitTestSource({ space: origin, offsetRay, entityTypes }).then(
            (source) => {
                if (entry.hitTests.get(key) === kept) {
                    kept.source = source;
                } else {
                    source.cancel();
                }
            },
            (error) => console.warn("The browser did not start a hit test of WebXR: " + error.message),
        );
        return key;
    }

    removeHitTest(id, key) {
        const kept = this.sessions.get(id)?.hitTests.get(key);
        if (kept === undefined) {
            return 0;
        }

        this.sessions.get(id).hitTests.delete(key);
        kept.source?.cancel();
        return 1;
    }

    // Answers the number of the anchor, 0 for a session without the feature `anchors` and -1 outside an animation frame.
    addAnchor(id, values) {
        const entry = this.sessions.get(id);
        if (entry === undefined || entry.frame === null) {
            return -1;
        }

        if (!entry.frame.createAnchor) {
            return 0;
        }

        const key = entry.nextTracked++;
        const kept = { anchor: null, failed: false, location: new Float64Array([0, ...values]) };
        entry.anchors.set(key, kept);
        const pose = new XRRigidTransform({ x: values[0], y: values[1], z: values[2] }, { x: values[3], y: values[4], z: values[5], w: values[6] });
        entry.frame.createAnchor(pose, entry.spaces.get(entry.space)).then(
            (anchor) => {
                if (entry.anchors.get(key) === kept) {
                    kept.anchor = anchor;
                } else {
                    anchor.delete();
                }
            },
            (error) => {
                kept.failed = true;
                console.warn("The browser did not make an anchor of WebXR: " + error.message);
            },
        );
        return key;
    }

    removeAnchor(id, key) {
        const kept = this.sessions.get(id)?.anchors.get(key);
        if (kept === undefined) {
            return 0;
        }

        this.sessions.get(id).anchors.delete(key);
        kept.anchor?.delete();
        return 1;
    }

    // The engine names the features of WebXR in camelCase, such as `handTracking` for `hand-tracking`, and the spaces by its own names, such as `stage` for `bounded-floor`.
    enabledFeatures(id) {
        const features = this.sessions.get(id)?.session?.enabledFeatures ?? [];
        const spaces = new Map(Object.entries(HaylenPageXr.kSpaces).map(([space, type]) => [type, space]));
        return features.map((name) => spaces.get(name) ?? name.replace(/-([a-z])/g, (dash, letter) => letter.toUpperCase())).join(",");
    }

    blendMode(id) {
        return this.sessions.get(id)?.session?.environmentBlendMode ?? "opaque";
    }

    // Answers 1 for a tracked pose, 0 for a pose that the browser emulates or for one that it lacks, which keeps the place it had last, -1 outside an animation frame and -2 for a space that the browser did not grant.
    locate(id, target, base, values) {
        const entry = this.sessions.get(id);
        if (entry === undefined || entry.frame === null) {
            return -1;
        }

        const targetSpace = entry.spaces.get(target);
        const baseSpace = entry.spaces.get(base);
        if (!targetSpace || !baseSpace) {
            return -2;
        }

        const pair = target + " in " + base;
        const location = entry.located.get(pair) ?? HaylenPageXr.newLocation();
        entry.located.set(pair, location);
        HaylenPageXr.writeLocation(location, 0, entry.frame.getPose(targetSpace, baseSpace));
        values.set(location.subarray(1));
        return location[0];
    }

    // The bounded floor space tells its bounds once the session runs and again after each reset, such as when the person set the area up again.
    followBounds(id, entry) {
        const stage = entry.spaces.get("stage");
        if (!stage) {
            return;
        }

        stage.addEventListener("reset", () => this.report(id, "boundsChanged", HaylenPageXr.kStates[entry.session.visibilityState], ""));
        if (HaylenPageXr.boundsOf(entry).length > 0) {
            this.report(id, "boundsChanged", HaylenPageXr.kStates[entry.session.visibilityState], "");
        }
    }

    static boundsOf(entry) {
        return entry?.spaces.get("stage")?.boundsGeometry ?? [];
    }

    boundsCount(id) {
        return HaylenPageXr.boundsOf(this.sessions.get(id)).length;
    }

    // Each point of the bounds lies on the floor, so the page writes its x and its z.
    bounds(id, values) {
        const points = HaylenPageXr.boundsOf(this.sessions.get(id));
        const count = Math.min(points.length, Math.floor(values.length / 2));
        for (let index = 0; index < count; ++index) {
            values[index * 2] = points[index].x;
            values[index * 2 + 1] = points[index].z;
        }

        return count * 2;
    }

    frameRates(id, values) {
        const entry = this.sessions.get(id);
        const rates = entry?.session?.supportedFrameRates;
        if (!rates) {
            return 0;
        }

        const count = Math.min(rates.length, values.length);
        values.set(rates.subarray(0, count));
        return count;
    }

    frameRate(id) {
        const entry = this.sessions.get(id);
        return entry?.session?.frameRate ?? 0;
    }

    // The browser takes the scale in the viewports of the next frames, and answers 0 where its views take none.
    requestViewScale(id, scale) {
        if (typeof XRView === "undefined" || typeof XRView.prototype.requestViewportScale !== "function") {
            return 0;
        }

        this.sessions.get(id).viewScale = scale;
        return 1;
    }

    // The layer that the views draw into, the WebGL layer or the projection layer of WebGPU, whose fixed foveation is null where the device has none.
    static layer(entry) {
        return entry.binding === null ? entry.session?.renderState.baseLayer : entry.layer;
    }

    foveation(id) {
        const entry = this.sessions.get(id);
        return entry === undefined ? 0 : (HaylenPageXr.layer(entry)?.fixedFoveation ?? 0);
    }

    setFoveation(id, level) {
        const layer = HaylenPageXr.layer(this.sessions.get(id));
        if (layer === undefined || layer === null || layer.fixedFoveation === undefined || layer.fixedFoveation === null) {
            return 0;
        }

        layer.fixedFoveation = level;
        return 1;
    }

    // The browser reprojects the projection layer of WebGPU by the depth that the engine draws, from the planes of the views of the frame, which it takes only when they change.
    setDepthRange(id, depthNear, depthFar) {
        const entry = this.sessions.get(id);
        if (entry === undefined || !HaylenPageXr.takesState(entry) || (entry.depthNear === depthNear && entry.depthFar === depthFar)) {
            return;
        }

        entry.depthNear = depthNear;
        entry.depthFar = depthFar;
        entry.session.updateRenderState({ depthNear, depthFar });
    }

    requestFrameRate(id, rate) {
        const entry = this.sessions.get(id);
        entry.session.updateTargetFrameRate(rate).catch((error) => console.warn("The device did not take the frame rate " + rate + " of the session of WebXR: " + error.message));
    }

    // The session reports that it stops after the call of the app, and that it ended once the browser ended it.
    end(id, entry = this.sessions.get(id)) {
        if (entry === undefined || entry.ended) {
            return;
        }

        entry.closing = true;
        if (entry.session === null) {
            return;
        }

        queueMicrotask(() => this.report(id, "stateChanged", "stopping", ""));
        entry.session.end().catch((error) => console.warn("The browser did not end the session of WebXR: " + error.message));
    }

    ended(id, entry) {
        entry.ended = true;
        this.hold(entry, false);
        this.report(id, "stateChanged", "ended", "");
    }

    // The engine released the session, so the page ends it and forgets it, also while the browser still starts it.
    release(id) {
        const entry = this.sessions.get(id);
        if (entry === undefined) {
            return;
        }

        entry.released = true;
        this.sessions.delete(id);
        this.end(id, entry);
    }

    refuse(id, error) {
        const kinds = { NotSupportedError: "unsupported", SecurityError: "denied", NotAllowedError: "denied" };
        this.report(id, kinds[error.name] ?? "failed", "ended", "The browser did not start the session of WebXR: " + error.message);
    }

    report(id, kind, state, message) {
        this.page.callEngine("haylen_web_xr_event", ["number", "string", "string", "string"], [id, kind, state, message]);
    }
}

// The Worker mode: the runtime runs in a dedicated worker that `haylen-worker.js` starts next to the runtime script of `Module.haylen.runtimeUrl`, `haylen.js` next to the page by default. The worker draws into the canvas as an `OffscreenCanvas` and reaches the page through messages: the page posts the input over the canvas, the state of the page that the engine reads during a frame, the requests of the editor and the calls of the page into the engine, and the worker posts the calls of the engine into the page, the answers of the editor and a heartbeat. So an editor ends a runtime that stops answering with `Module.haylen.editor.terminate()` while the page goes on. The bridge offers the page side the same functions as the engine side does on the page.
class HaylenWorkerBridge {
    // The kinds of input that the worker translates, in the order of `worker::Runtime::Change` and `Touches::Phase` of the engine.
    static kChanges = { focusGained: 0, focusLost: 1, mouseEnter: 2, mouseLeave: 3, resized: 4 };
    static kPhases = { pointerdown: 0, pointermove: 1, pointerup: 2, pointercancel: 3 };
    static kHovers = { pointerenter: 0, pointermove: 1, pointerleave: 2 };
    // The keys that reach the app, which the worker reads by their `code`. The page keeps the keys that would scroll it or move its focus from doing so while they go to the app.
    static kPageKeys = new Set(["ArrowUp", "ArrowDown", "ArrowLeft", "ArrowRight", "Space", "Tab", "Backspace", "PageUp", "PageDown", "Home", "End"]);
    // The buttons and axes of the standard mapping of the Gamepad API, whose triggers are the buttons 6 and 7.
    static kGamepadButtons = 17;
    // A button is down from this value on, as the engine reads it in `worker::Gamepads`.
    static kGamepadDownPoint = 0.5;
    // Why a runtime that ended takes no request, by how it ended.
    static kRefusals = { disposed: "The runtime was disposed of, so it takes no more requests.", terminated: "The worker of the runtime was terminated, so it takes no more requests." };
    static kGamepadAxes = 4;

    constructor(page) {
        this.page = page;
        this.thread = null;
        this.queued = [];
        this.requests = new Map();
        this.nextRequest = 1;
        this.heartbeat = 0;
        this.running = false;
        this.ended = null;
        this.refusal = "";
        this.mixer = {};
        this.paused = false;
        this.gamepads = { revision: 0, key: "", sent: "", pads: [], presses: new Map() };
    }

    // What the page posts before the worker started waits for it, and an ended worker hears nothing more.
    post(message, transfer) {
        if (this.thread !== null) {
            this.thread.postMessage(message, transfer || []);
        } else if (this.ended === null) {
            this.queued.push({ message, transfer });
        }
    }

    setState(values) {
        this.post({ type: "state", values });
    }

    // The calls of the page into the engine, which the worker makes in the order they arrive.
    call(name, returns, types, values) {
        this.post({ type: "engine", name, types, values });
    }

    isPaused() {
        return this.paused;
    }

    connectAudio(device, port) {
        this.post({ type: "audioPort", device, port }, [port]);
    }

    failAudio(device, reason) {
        this.post({ type: "audioFailed", device, reason });
    }

    mixerStats() {
        return this.mixer;
    }

    openStream(key, kind, args) {
        this.post({ type: "stream", operation: "open", key, kind, args });
    }

    // The frame is a copy that the worker owns and closes, so the source stays with the plugin.
    pushVideo(key, source, width, height, time) {
        const frame = new VideoFrame(source, { timestamp: Math.round(time * 1e6) });
        this.post({ type: "stream", operation: "video", key, frame, width, height, time }, [frame]);
        return true;
    }

    pushAudio(stream, samples, channels) {
        const frames = Math.min(samples.length / channels, stream.room);
        if (frames > 0) {
            stream.room -= frames;
            stream.sent += frames;
            this.post({ type: "stream", operation: "audio", key: stream.key, channels, samples: samples.slice(0, frames * channels) });
        }

        return frames;
    }

    request(method, params) {
        if (method !== "plugins" || this.ended !== null) {
            return this.ask({ type: "request", method, params });
        }

        const request = this.nextRequest++;
        return this.page.plugins.load(params).then((result) => ({ request, ...result }));
    }

    // The bytes of the side modules move to the worker.
    loadPluginLibraries(plugins) {
        return this.ask({ type: "pluginLibraries", plugins }, plugins.map((plugin) => plugin.module.buffer));
    }

    // Posts a message that the worker answers by its id, and settles with that answer.
    ask(message, transfer) {
        return new Promise((resolve, reject) => {
            if (this.ended !== null) {
                reject(HaylenWorkerBridge.failure(this.ended, HaylenWorkerBridge.kRefusals[this.ended] ?? this.refusal));
                return;
            }

            const id = this.nextRequest++;
            this.requests.set(id, { method: message.method, resolve, reject });
            this.post({ ...message, id }, transfer);
        });
    }

    static failure(code, message) {
        return Object.assign(new Error(message), { code });
    }

    // The state of the page that the engine reads during a frame: the pixels of the screen under the canvas box with those in each CSS pixel, the safe area, the fold, the orientation, fullscreen, the text of the clipboard and the screens, which the page posts again whenever they change.
    pageState() {
        const page = this.page;
        return {
            canvasPixels: page.layout.canvasPixels(),
            safeArea: page.layout.safeAreaInsets(),
            fold: page.layout.fold(),
            orientation: HaylenOrientation.current(),
            fullscreen: page.fullscreen.isFullscreen(),
            clipboard: page.clipboard.text,
            displays: page.screens.describe(),
            nativePlugins: page.plugins.ids(),
        };
    }

    postLayout() {
        if (this.ended !== null) {
            return;
        }

        this.page.layout.forget();
        this.setState(this.pageState());
    }

    forwardKey(event) {
        if (event.type !== "keydown" && event.type !== "keyup") {
            return;
        }

        if (HaylenWorkerBridge.kPageKeys.has(event.code)) {
            event.preventDefault();
        }

        this.call("haylen_worker_key", null, ["string", "number", "number", "number"], [event.code, event.type === "keydown" ? 1 : 0, event.repeat ? 1 : 0, HaylenPageInput.readModifiers(event)]);
    }

    // The state of a controller, whose presses count on from the last ones of its place, also after a controller left it, so a frame of the worker that comes late hears every press and takes no new count for one.
    static readPad(pad, last, counts) {
        const buttons = Array.from({ length: HaylenWorkerBridge.kGamepadButtons }, (_, place) => {
            const button = pad.buttons[place];
            return button === undefined ? 0 : place === 6 || place === 7 ? button.value : button.pressed ? 1 : 0;
        });
        const axes = Array.from({ length: HaylenWorkerBridge.kGamepadAxes }, (_, place) => pad.axes[place] || 0);
        const presses = buttons.map((value, place) => {
            const wasDown = last !== undefined && last.buttons[place] >= HaylenWorkerBridge.kGamepadDownPoint;
            const pressed = value >= HaylenWorkerBridge.kGamepadDownPoint && !wasDown;
            return (counts === undefined ? 0 : counts[place]) + (pressed ? 1 : 0);
        });
        return { index: pad.index, id: pad.id, buttons, presses, axes };
    }

    // Reads the controllers in the standard mapping of the Gamepad API at every animation frame of the page and posts them whenever they changed, with a new revision whenever one connected or left.
    readGamepads() {
        const connected = this.connectedGamepads();
        if (connected === null) {
            return;
        }
        const last = new Map(this.gamepads.pads.map((pad) => [pad.index, pad]));
        const pads = connected.filter((pad) => pad && pad.connected && pad.mapping === "standard").map((pad) => HaylenWorkerBridge.readPad(pad, last.get(pad.index), this.gamepads.presses.get(pad.index)));
        for (const pad of pads) {
            this.gamepads.presses.set(pad.index, pad.presses);
        }

        this.gamepads.pads = pads;
        const key = pads.map((pad) => pad.index + ":" + pad.id).join("\n");
        if (key !== this.gamepads.key) {
            this.gamepads.key = key;
            this.gamepads.revision += 1;
        }

        const sent = JSON.stringify(pads);
        if (sent !== this.gamepads.sent) {
            this.gamepads.sent = sent;
            this.setState({ gamepads: { revision: this.gamepads.revision, pads } });
        }

        if (this.ended === null) {
            requestAnimationFrame(() => this.readGamepads());
        }
    }

    // The controllers of the browser, or nothing where the permissions policy of the page or of its frame keeps them from it, which stays so while the page lives.
    connectedGamepads() {
        try {
            return navigator.getGamepads ? navigator.getGamepads() : [];
        } catch (error) {
            const { summary, instructions } = HaylenRequirements.describe("permissionsPolicy", "gamepad");
            const message = "The app reads no gamepad, since it needs " + summary + ", which the page lacks. " + instructions;
            console.warn(message);
            this.page.notify("onLog", "warning", message);
            return null;
        }
    }

    changed(change) {
        this.call("haylen_worker_change", null, ["number"], [change]);
    }

    // Pointers of a mouse go to the engine as the mouse, captured by the canvas while a button is down, and touches and pens that touch as fingers, with their positions in CSS pixels of the canvas box and what a pen reports. A pen that hovers moves the pointer.
    pointer(event) {
        const canvas = Module.canvas;
        const pen = event.pointerType === "pen";
        const finger = event.pointerType === "touch" || pen;
        if (pen && event.type === "pointermove" && event.buttons === 0) {
            this.hover(event);
            return;
        }

        if (finger) {
            const samples = event.type === "pointermove" && event.getCoalescedEvents ? event.getCoalescedEvents() : [];
            for (const sample of samples.length > 0 ? samples : [event]) {
                this.touch(event, sample, pen);
            }

            return;
        }

        if (event.type === "pointercancel") {
            return;
        }

        if (event.type === "pointerdown") {
            canvas.setPointerCapture(event.pointerId);
        }

        for (const change of HaylenPageInput.readMouse(event)) {
            const values = [change, event.button, event.offsetX, event.offsetY, event.movementX || 0, event.movementY || 0, HaylenPageInput.readModifiers(event), HaylenWorkerBridge.momentOf(event)];
            this.call("haylen_worker_mouse", null, ["number", "number", "number", "number", "number", "number", "number", "number"], values);
        }
    }

    // The page and the worker each count the time stamps of events from an origin of their own, so the input reaches the worker in the clock that both share, the time origin of the page plus the time stamp of the event.
    static momentOf(event) {
        return performance.timeOrigin + event.timeStamp;
    }

    // A move of a finger reaches the engine as every sample that the browser coalesced into it, each with its own time stamp, so the speed of the finger reads every sample of the screen.
    touch(event, sample, pen) {
        const types = ["number", "number", "number", "number", "number", "number", "number", "number", "number", "number", "number"];
        const values = [event.pointerId, HaylenWorkerBridge.kPhases[event.type], sample.offsetX, sample.offsetY, HaylenPageInput.readModifiers(event), pen ? 1 : 0, sample.pressure, sample.tiltX, sample.tiltY, sample.twist, HaylenWorkerBridge.momentOf(sample)];
        this.call("haylen_worker_touch", null, types, values);
    }

    hover(event) {
        const values = [HaylenWorkerBridge.kHovers[event.type], event.offsetX, event.offsetY, HaylenPageInput.readModifiers(event), event.pressure, event.tiltX, event.tiltY, event.twist, HaylenWorkerBridge.momentOf(event)];
        this.call("haylen_worker_hover", null, ["number", "number", "number", "number", "number", "number", "number", "number", "number"], values);
    }

    // The mouse enters and leaves the canvas as the window, and a pen as the pointer it hovers with.
    entered(event, change) {
        if (event.pointerType === "pen") {
            this.hover(event);
            return;
        }

        this.changed(change);
    }

    resized() {
        this.postLayout();
        this.changed(HaylenWorkerBridge.kChanges.resized);
    }

    // The page posts all of its input to the worker, with the layout of the page whenever it changes.
    watchInput() {
        const canvas = Module.canvas;
        const changes = HaylenWorkerBridge.kChanges;
        const postLayout = () => this.postLayout();
        for (const type of ["pointerdown", "pointermove", "pointerup", "pointercancel"]) {
            this.page.listen(canvas, type, (event) => this.pointer(event));
        }

        this.page.listen(canvas, "pointerenter", (event) => this.entered(event, changes.mouseEnter));
        this.page.listen(canvas, "pointerleave", (event) => this.entered(event, changes.mouseLeave));
        this.page.listen(canvas, "wheel", (event) => {
            this.call("haylen_worker_scroll", null, ["number", "number", "number", "number", "number"], [...HaylenPageInput.readScroll(event), HaylenWorkerBridge.momentOf(event)]);
            event.preventDefault();
        }, { passive: false });
        this.page.listen(window, "focus", () => this.changed(changes.focusGained));
        this.page.listen(window, "blur", () => this.changed(changes.focusLost));
        this.page.observeSize(canvas, () => this.resized());
        this.page.listen(window, "resize", postLayout);
        this.page.listen(window, "scroll", postLayout, { passive: true });
        this.page.listen(document, "fullscreenchange", postLayout);
        this.page.listen(document, "webkitfullscreenchange", postLayout);

        if (screen.orientation) {
            this.page.listen(screen.orientation, "change", postLayout);
        }

        if (navigator.devicePosture) {
            this.page.listen(navigator.devicePosture, "change", postLayout);
        }

        HaylenPageInput.watchDensity(this.page, () => this.resized());
        this.page.reportVisibility();
        this.readGamepads();
    }

    // The worker draws through another graphics API, for which the page hands it a new canvas.
    renewCanvas() {
        this.page.renewCanvas();
        const canvas = Module.canvas.transferControlToOffscreen();
        this.post({ type: "canvas", canvas }, [canvas]);
    }

    // Ends the worker with every request that waits for it, and the page side with it.
    release(ending, message) {
        this.ended = ending;
        this.queued.length = 0;

        if (this.thread !== null) {
            this.thread.terminate();
            this.thread = null;
        }

        for (const request of this.requests.values()) {
            request.reject(HaylenWorkerBridge.failure(ending, message));
        }

        this.requests.clear();
        return this.page.release(ending, message);
    }

    terminate() {
        if (this.ended !== null) {
            return Promise.resolve();
        }

        return this.release("terminated", "The worker of the runtime was terminated before it answered.").then(() => this.page.notify("onStopped", { status: null }));
    }

    // The page ends the worker once it disposed of the runtime, after the page closed its audio contexts.
    answer(message) {
        const request = this.requests.get(message.id);
        this.requests.delete(message.id);
        if (request === undefined) {
            return;
        }

        if (message.ok && (request.method === "pause" || request.method === "resume")) {
            this.paused = message.result.paused;
        }

        const settle = () => (message.ok ? request.resolve(message.result) : request.reject(HaylenWorkerBridge.failure(message.error.code, message.error.message)));
        if (request.method !== "dispose") {
            settle();
            return;
        }

        // The runtime ended also when its user data did not reach the database, which the answer tells.
        this.release("disposed", HaylenWorkerBridge.kRefusals.disposed).then(settle, request.reject);
    }

    // Runs a call of the engine into the page by the path of its function on the page side. An app that starts never starts paused, whatever the editor asked of the app before it. The statistics carry the numbers of the mixer, which the page merges with what its audio context tells.
    callPage(path, values) {
        if (path === "reportStats") {
            this.mixer = values[0].mixer;
            delete values[0].mixer;
        } else if (path === "reportStarted") {
            this.paused = false;
        }

        const names = path.split(".");
        const owner = names.slice(0, -1).reduce((value, name) => value[name], this.page);
        const name = names[names.length - 1];
        if (typeof owner[name] !== "function") {
            throw new Error("The page and the worker of the runtime come from different builds of Haylen, since the page has no \"" + path + "\" that the worker asks for. Upload every file of the runtime from one build and load the page again.");
        }

        owner[name](...values);
    }

    receive(message) {
        switch (message.type) {
        case "page":
            this.callPage(message.path, message.values);
            return;
        case "ready":
            this.running = true;
            this.watchInput();
            this.page.started();
            this.postLayout();
            return;
        case "answer":
            this.answer(message);
            return;
        case "heartbeat":
            this.heartbeat = performance.now();
            return;
        default:
            throw new Error("The page and the worker of the runtime come from different builds of Haylen, since the page does not know the message \"" + message.type + "\" of the worker. Upload every file of the runtime from one build and load the page again.");
        }
    }

    // A failure that escapes the code of the worker reaches the page as an error of the runtime. One before the runtime runs, such as a script that did not load, whose event carries no message, ends the worker.
    fail(event) {
        event.preventDefault();
        if (this.running) {
            this.page.reportFailure("runtime", "frame", "The worker of the runtime failed: " + event.message);
            return;
        }

        this.refuseStart(event.message ? "The worker of the runtime failed before it started: " + event.message : "The script \"haylen-worker.js\" of the runtime did not load. Upload it next to \"haylen-page.js\", from the same build, and load the page again.");
    }

    // Nothing starts without the worker, so the page and every request of the editor hear why.
    refuseStart(message) {
        if (this.ended !== null) {
            return;
        }

        this.page.reportFailure("runtime", "startup", message);
        this.refusal = message;
        this.release("failed", message).catch((error) => console.error(error.message));
    }

    // A page holds the start of the worker as it holds the module on the page: the functions of `Module.preRun` run first, and `Module.addRunDependency` holds the start until `Module.removeRunDependency` releases every dependency, as a loader does while it loads the web modules of plugins.
    static runPreRun() {
        const dependencies = new Set();
        let release = null;
        const released = new Promise((resolve) => (release = resolve));
        Module.addRunDependency = (name) => dependencies.add(name);
        Module.removeRunDependency = (name) => {
            dependencies.delete(name);
            if (dependencies.size === 0) {
                release();
            }
        };

        for (const work of [].concat(Module.preRun || [])) {
            work();
        }

        if (dependencies.size === 0) {
            release();
        }

        return released;
    }

    // The bytes of the options that move to the worker, which leave the page.
    static bytesOf(value) {
        return value instanceof ArrayBuffer ? value : ArrayBuffer.isView(value) ? value.buffer : null;
    }

    // Starts the worker once the page read the device, with the canvas, the options of the page and the state that the engine reads as it starts. The bytes of the package that the page holds move to the worker, the module that it compiled goes along, and the addresses of the page become absolute, since the worker resolves addresses against its own script.
    async start() {
        const page = this.page;
        await Promise.all([page.device.read(), HaylenWorkerBridge.runPreRun()]);

        // An editor that ended the runtime while the page read the device starts no worker.
        if (this.ended !== null) {
            return;
        }

        const options = page.options;
        const script = options.runtimeUrl ? new URL(options.runtimeUrl, document.baseURI).href : page.runtimeFile("haylen.js");
        const offscreen = Module.canvas.transferControlToOffscreen();
        const launch = {
            development: options.development,
            developmentServer: options.developmentServer,
            environment: options.environment,
            addresses: options.addresses,
            graphicsApi: options.graphicsApi,
            arguments: options.arguments,
            storageNamespace: options.storageNamespace,
            appGroups: options.appGroups,
            projectBudget: options.projectBudget,
            packageUrl: options.packageUrl ? new URL(options.packageUrl, document.baseURI).href : undefined,
            pluginLibraries: options.pluginLibraries ? options.pluginLibraries.map((library) => ({ ...library, url: new URL(library.url, document.baseURI).href })) : undefined,
            packageData: options.packageData,
            wasmModule: options.wasmModule,
            release: options.release ? { ...options.release, address: new URL(options.release.address, document.baseURI).href } : undefined,
        };
        delete options.wasmModule;
        const packageBytes = HaylenWorkerBridge.bytesOf(options.packageData);
        const state = { ...this.pageState(), followsLoadProgress: page.followsLoadProgress(), systemInfo: page.device.systemInfo(), handheld: page.isHandheld(), languages: page.device.languages(), contentStore: page.contentStoreAddress(), canvasSelector: page.canvasSelector(), audioSupported: page.audio.isSupported(), audioLocks: [], audioRoute: page.audio.getRoute(), audioSession: page.audioSession.state(), gamepads: { revision: 0, pads: [] } };
        this.heartbeat = performance.now();
        this.thread = new Worker(page.runtimeFile("haylen-worker.js"));
        this.thread.onmessage = (event) => this.receive(event.data);
        this.thread.onerror = (event) => this.fail(event);
        this.post({ type: "start", script, canvas: offscreen, options: launch, state }, packageBytes === null ? [offscreen] : [offscreen, packageBytes]);

        for (const { message, transfer } of this.queued.splice(0)) {
            this.post(message, transfer);
        }
    }
}

// The page side of the runtime, as `Module.haylenPage`, which owns what needs the document and answers every call of the engine into the page. It writes the API of the runtime into `Module.haylen` and reads the options and the callbacks that the page sets there.
class HaylenPage {
    static kLevels = ["debug", "info", "warning", "error"];

    // The worker of the Worker mode runs the engine side alone, so the page side starts only on a page.
    static install(module) {
        if (typeof document === "undefined") {
            return;
        }

        module.haylen = module.haylen || {};
        module.haylenPage = new HaylenPage(module.haylen, module.haylenRuntime ?? null);
    }

    constructor(options, runtime) {
        if (options.hosting !== undefined && options.hosting !== "worker") {
            throw new Error("The field \"Module.haylen.hosting\" is \"worker\" for the Worker mode, or absent for the runtime on the page.");
        }

        if (options.hosting === undefined && runtime === null) {
            throw new Error("The page loaded \"haylen-page.js\" alone, which runs the runtime in a worker. Set \"Module.haylen.hosting\" to \"worker\", or load the runtime script, such as \"haylen.js\", to run the runtime on the page.");
        }

        this.options = options;
        this.ending = new AbortController();
        this.hostedInWorker = options.hosting === "worker";
        this.runtimeReady = false;
        this.waiting = [];
        // The graphics API that the canvas holds a context of, and what follows the canvas, which moves along when another canvas takes its place.
        this.canvasApi = null;
        this.canvasFollowers = [];
        this.device = new HaylenDevice(this);
        this.payloads = new HaylenPayloads(this.hostedInWorker ? null : Module.VarnDataView);
        this.bridge = new HaylenBridge(this);
        this.pluginScreens = new HaylenPluginScreens(this);
        this.requirements = new HaylenRequirements(this);
        this.plugins = new HaylenPlugins(this);
        this.editorExtensions = new HaylenEditorExtensions(this);
        this.serviceWorker = new HaylenServiceWorker(this);
        this.openedFiles = new HaylenOpenedFiles(this);
        this.droppedFiles = new HaylenDroppedFiles(this);
        this.overlays = new HaylenOverlays(this);
        this.accessibility = new HaylenAccessibilityMirror(this, { window, canvas: () => Module.canvas, drawableWidth: () => this.layout.drawableWidth });
        this.streams = new HaylenPageStreams(this);
        this.layout = new HaylenPageLayout(this);
        this.screens = new HaylenScreens(this);
        this.outputs = new HaylenOutputs(this);
        this.textFields = new HaylenTextFields(this);
        this.input = new HaylenPageInput(this);
        this.audio = new HaylenPageAudio(this);
        this.audioSession = new HaylenAudioSession(this);
        this.video = new HaylenPageVideos(this);
        this.gated = new HaylenGatedCalls(this);
        this.fullscreen = new HaylenFullscreen(this);
        this.pointerLock = new HaylenPointerLock(this);
        this.wakeLock = new HaylenWakeLock(this);
        this.clipboard = new HaylenClipboard(this);
        this.notices = new HaylenNotices(this);
        this.screenOrientation = new HaylenOrientation(this);
        this.peerConnections = new HaylenPeerConnections(this);
        this.nativeViews = new HaylenNativeViews(this);
        this.xr = new HaylenPageXr(this);
        // The engine side: the `HaylenRuntime` of `haylen-runtime.js` on the page, and the bridge to the worker in the Worker mode.
        this.worker = this.hostedInWorker ? new HaylenWorkerBridge(this) : null;
        this.engine = this.worker ?? runtime;

        this.installApi(options);
        this.pluginScreens.follow();
        this.input.listen();
        this.layout.follow();
        this.screens.follow();
        this.clipboard.follow();
        this.wakeLock.follow();
        this.screenOrientation.follow();
        this.openedFiles.follow();
        this.droppedFiles.follow();

        if (options.serviceWorker !== undefined) {
            this.serviceWorker.register(options.serviceWorker);
        }

        // The web modules of the plugins of the list that the page names import from now on, next to the download and the compile of the module, and the start of the app holds until each one loaded, before the module starts on the page or the worker starts.
        if (options.pluginList !== undefined) {
            this.plugins.importList(options.pluginList);
            Module.preRun = [].concat(Module.preRun || [], () => this.plugins.holdStart());
        }

        if (this.worker !== null) {
            this.worker.start().catch((error) => this.worker.refuseStart("The worker of the runtime could not start: " + error.message));
            return;
        }

        // The page reads the device before the runtime starts, so the engine knows it on the first frame.
        runtime.attachPage(this);
        Module.preRun.push(() => {
            runtime.holdStart("haylen-device", "the description of the device");
            this.device.read().then(() => runtime.releaseStart("haylen-device", "the description of the device"));
        });
        Module.postRun.push(() => {
            this.input.followCanvas();
            this.started();
        });
    }

    // The API of the runtime that the page and the web modules of plugins use.
    installApi(haylen) {
        haylen.openLink = (url) => this.bridge.openLink(url);
        haylen.playAnyway = () => this.screenOrientation.playAnyway();
        haylen.createPluginContext = (id, parameters, userActivation) => this.plugins.createContext(id, parameters, userActivation);
        haylen.nativePlugins = () => this.plugins.ids();
        this.editor = this.worker !== null ? new HaylenWorkerEditor(this.worker, this.editorExtensions) : new HaylenEditor(this.engine, this.editorExtensions);
        haylen.editor = this.editor;
    }

    // The files of the runtime lie next to its script, whose folder Emscripten knows on the page, while in the Worker mode the page names the script.
    runtimeFile(name) {
        const address = HaylenPage.addressOf(this.options, name);
        return this.hostedInWorker ? new URL(address, new URL(this.options.runtimeUrl || "haylen.js", document.baseURI)).href : locateFile(address);
    }

    // The engine side starts the worker of the content store, on the page and in the worker of the Worker mode alike.
    contentStoreAddress() {
        return this.runtimeFile("haylen-content-store.js");
    }

    // A page that names `Module.haylen.addresses`, as the sites of releases do, loads each file by its address there, and any other page loads the files by their names.
    static addressOf(options, name) {
        if (options.addresses === undefined) {
            return name.split("/").map(encodeURIComponent).join("/");
        }

        if (!Object.hasOwn(options.addresses, name)) {
            throw new Error("The field \"Module.haylen.addresses\" of the page names no address of the file \"" + name + "\". Build the app again.");
        }

        return options.addresses[name];
    }

    // What a plugin or the browser still reports once the runtime ended reaches no engine.
    callEngine(name, types, values) {
        if (!this.hasEnded()) {
            this.engine.call(name, null, types, values);
        }
    }

    hasEnded() {
        return this.ending.signal.aborted;
    }

    whenEnded(work) {
        this.ending.signal.addEventListener("abort", work);
    }

    // Listens until the runtime ends to what outlives it: the document, the window, the canvas or a part of the browser. What listens to the canvas goes along to the one that takes its place.
    listen(target, type, listener, options = {}) {
        const kept = { ...options, signal: this.ending.signal };
        target.addEventListener(type, listener, kept);
        if (target === Module.canvas) {
            this.canvasFollowers.push({
                leave: (canvas) => canvas.removeEventListener(type, listener, kept),
                follow: (canvas) => canvas.addEventListener(type, listener, kept),
            });
        }
    }

    // A canvas that held the context of one graphics API gives none of another, so a window that opens for another one draws into a new canvas. Returns whether the canvas takes the graphics API now.
    readyCanvas(api) {
        if (this.canvasApi !== null && this.canvasApi !== api) {
            this.renewCanvas();
        }

        this.canvasApi = api;
        return true;
    }

    // Puts a new canvas in the place of the one that held the context of another graphics API, with its attributes and its style, everything that listens to it and the focus.
    renewCanvas() {
        const before = Module.canvas;
        const canvas = before.cloneNode(false);
        const focused = document.activeElement === before;
        this.nativeViews.leaveCanvas();
        for (const follower of this.canvasFollowers) {
            follower.leave(before);
        }

        before.replaceWith(canvas);
        Module.canvas = canvas;
        for (const follower of this.canvasFollowers) {
            follower.follow(canvas);
        }

        this.accessibility.followCanvas();
        if (focused) {
            canvas.focus({ preventScroll: true });
        }
    }

    // Follows the size of an element of the page until the runtime ends.
    observeSize(element, changed, options = {}) {
        const observer = new ResizeObserver(changed);
        observer.observe(element, options);
        if (element === Module.canvas) {
            this.canvasFollowers.push({ leave: (canvas) => observer.unobserve(canvas), follow: (canvas) => observer.observe(canvas, options) });
        }

        this.whenEnded(() => observer.disconnect());
        return observer;
    }

    // A start that cannot go on tells the page why and ends the page side, which waits for no runtime any more.
    refuseStart(message) {
        if (this.hasEnded()) {
            return;
        }

        this.reportFailure("runtime", "startup", message);
        this.release("failed", message).catch((error) => console.error(error.message));
    }

    // Ends the page side with the runtime, on the page and in the Worker mode alike, so the document is again as the site made it: it hears nothing of the browser any more and holds no lock, element, window, video, sound or plugin for the app, whatever the app still held.
    async release(ending, message) {
        this.ending.abort();
        this.pluginScreens.release();
        this.bridge.cancelEvery();
        this.textFields.release();
        this.video.closeAll();
        this.audio.outputs.clear();
        this.outputs.closeAll();
        this.nativeViews.releaseEvery();
        this.accessibility.release();
        this.wakeLock.release();
        this.pointerLock.release();
        this.clipboard.release();
        this.device.stopEvery();
        this.peerConnections.releaseEvery();
        Module.canvas?.style.removeProperty("cursor");
        const freed = Promise.all([this.fullscreen.release(), this.screenOrientation.release()]).catch((error) => console.warn("The browser kept a mode of the app that ended: " + error.message));
        await this.plugins.end(ending, message);
        this.overlays.release();
        this.layout.release();
        await freed;
        await this.audio.dispose();
        this.audioSession.dispose();
    }

    // Work that needs the WebAssembly runtime waits for it, and events wait for the first app, so plugins may call in while they load before the runtime starts.
    whenReady(work) {
        if (this.runtimeReady) {
            work();
            return;
        }

        this.waiting.push(work);
    }

    // Once the runtime runs, the page takes the work that waited for it and follows the canvas and the document. A hidden page sends the app to the background and a page that goes away makes the user data durable.
    started() {
        this.runtimeReady = true;
        for (const work of this.waiting.splice(0)) {
            work();
        }

        this.textFields.follow();
        this.pointerLock.follow();
        this.listen(document, "visibilitychange", () => {
            this.reportVisibility();
            this.audio.unlock();
        });
        // A browser that freezes a hidden page, as Chromium does with the Page Lifecycle API, may discard it without another event, so the files become durable before it freezes too, and a page that resumes takes the state that its visibility tells.
        this.listen(window, "pagehide", () => this.callEngine("haylen_web_page_hidden", [], []));
        this.listen(document, "freeze", () => this.callEngine("haylen_web_page_hidden", [], []));
        this.listen(document, "resume", () => this.reportVisibility());
        this.audio.follow();
        this.audioSession.follow();
    }

    // The worker of the Worker mode stops its animation frames while the page hides, so it learns of the visibility of the page too.
    reportVisibility() {
        const visible = document.visibilityState === "visible" ? 1 : 0;
        this.callEngine("haylen_web_visibility", ["number"], [visible]);

        if (this.worker !== null) {
            this.callEngine("haylen_worker_visibility", ["number"], [visible]);
        }
    }

    // The runtime reports from inside a frame, so page callbacks run right after it and may call back into the runtime, even to restart the app.
    notify(name, ...values) {
        const callback = this.options[name];
        if (typeof callback === "function") {
            queueMicrotask(() => callback(...values));
        }
    }

    // Lays an element over the box of the canvas.
    static coverBox(element, box) {
        element.style.left = box.left + "px";
        element.style.top = box.top + "px";
        element.style.width = box.width + "px";
        element.style.height = box.height + "px";
    }

    // Varn also prints every line to `stdout`, which already reaches the browser console, so pages only get the structured copy here.
    reportLog(level, message) {
        this.notify("onLog", HaylenPage.kLevels[level] || "info", message);
    }

    // Errors arrive as the error records of the editor contract, with an empty `file` when no script position is known. The web modules of plugins hear them as the event `appErrorRaised` of the engine.
    reportError(error) {
        this.notify("onError", error);
    }

    // Reports a failure of the runtime itself, which no script raised, as such a record.
    reportFailure(code, phase, message) {
        this.reportError({ code, phase, message, file: "", line: 0, traceback: "", frames: [] });
    }

    reportStarted(app) {
        this.bridge.startApp();
        this.notify("onStarted", app);
    }

    // The app ended, with the status that its quit named, 0 unless it named another.
    reportStopped(status) {
        this.notify("onStopped", { status });
    }

    // Whether the page shows the progress of what the start of the app downloads.
    followsLoadProgress() {
        return typeof this.options.onLoadProgress === "function";
    }

    // The splash of the page ends once the app drew its first frame and the splash of `haylen.json` lasted its duration, fading out over the seconds it gives.
    reportSplashEnded(fadeOut) {
        this.notify("onSplashEnded", { fadeOut });
    }

    // Reports of hot reload arrive after every batch of changes that applied, as `{revision, outcome, restarted: false, files, modules, restored, assets, rejected, resumed, milliseconds}`, or as `{revision, outcome, restarted: true, reason, files}` before a restart.
    reportReloaded(report) {
        this.notify("onReloaded", report);
    }

    // The message of a log point of the editor, as `{path, line, message}`.
    reportLogPoint(hit) {
        this.notify("onLogPoint", hit);
    }

    // Statistics arrive about once per second while the app runs: fps, frame times, renderer counters, cached assets, audio voices, profiler scopes and the audio output.
    reportStats(stats) {
        stats.audio = this.audio.stats();
        this.notify("onStats", stats);
    }

    // The downloads of the module and of the package that the engine side follows.
    reportLoadProgress(progress) {
        this.notify("onLoadProgress", progress);
    }

    canvasSelector() {
        if (!(Module.canvas instanceof HTMLCanvasElement) || !Module.canvas.id) {
            throw new Error("The property \"Module.canvas\" must be a canvas element with an id.");
        }

        return "#" + CSS.escape(Module.canvas.id);
    }

    canvasPixels() {
        return this.layout.canvasPixels();
    }

    setDrawableWidth(width) {
        this.layout.setDrawableWidth(width);

        if (this.worker !== null) {
            this.worker.postLayout();
        }
    }

    safeAreaInsets() {
        return this.layout.safeAreaInsets();
    }

    fold() {
        return this.layout.fold();
    }

    dispatch(call, method, params, buffers) {
        this.bridge.dispatch(call, method, params, buffers);
    }

    cancel(call) {
        this.bridge.cancel(call);
    }

    deliver(event, payload) {
        this.plugins.deliver(event, JSON.parse(payload));
    }

    openScreen(id, plugin, name, params, buffers, state) {
        this.pluginScreens.open(id, plugin, name, params, buffers, state);
    }

    cancelScreen(id) {
        this.pluginScreens.cancel(id);
    }

    nativePlugins() {
        return this.plugins.ids();
    }

    systemInfo() {
        return this.device.systemInfo();
    }

    // Whether a finger is the main input of the page, as on a phone, a tablet or a headset, which tells the kind of device and not how fast it is.
    isHandheld() {
        return this.device.handheld.matches;
    }

    languages() {
        return this.device.languages();
    }

    displays() {
        return this.screens.describe();
    }

    requestEveryScreen(id) {
        this.screens.requestEvery(id);
    }

    openOutput(number, display, title, fullscreen, width, height) {
        this.outputs.openOutput(number, display, title, fullscreen, width, height);
    }

    closeOutput(number) {
        this.outputs.close(number);
    }

    outputCanvas(number) {
        return this.outputs.canvasOf(number);
    }

    updateOutputAccessibility(number, records) {
        this.outputs.updateAccessibility(number, records);
    }

    setFullscreen(id, value, display) {
        this.fullscreen.set(id, value, display);
    }

    isFullscreen() {
        return this.fullscreen.isFullscreen();
    }

    keepScreenOn(id, value) {
        this.wakeLock.keepOn(id, value);
    }

    lockPointer(id, value, raw) {
        this.pointerLock.lock(id, value, raw);
    }

    writeClipboard(id, text) {
        this.clipboard.write(id, text);
    }

    readClipboard(id) {
        this.clipboard.read(id);
    }

    readNotice(id, file) {
        this.notices.read(id, file);
    }

    clipboardText() {
        return this.clipboard.text;
    }

    orientation() {
        return HaylenOrientation.current();
    }

    lockOrientation(id, value) {
        this.screenOrientation.lock(id, value);
    }

    streamOpened(key, opened, room) {
        this.streams.opened(key, opened, room);
    }

    streamRoom(key, room, received) {
        this.streams.roomChanged(key, room, received);
    }

    // The worker asks the page for what only the document has.
    setTitle(title) {
        document.title = title;
    }

    setCursor(cursor) {
        Module.canvas.style.cursor = cursor;
    }

    // The Gamepad API runs the motors through the vibration actuator of the controller, the strong motor at the low intensity and the weak one at the high intensity, where the browser offers it, and ignores the request elsewhere, as the controllers of the engine do without motors.
    rumbleGamepad(index, low, high, seconds) {
        const pad = navigator.getGamepads ? navigator.getGamepads()[index] : null;
        const actuator = pad ? pad.vibrationActuator : null;
        if (!actuator || typeof actuator.playEffect !== "function") {
            return;
        }

        const refused = (error) => console.info("The controller did not run its motors: " + error.message);
        if (seconds <= 0 || (low <= 0 && high <= 0)) {
            actuator.reset().catch(refused);
            return;
        }

        actuator.playEffect("dual-rumble", { duration: seconds * 1000, strongMagnitude: low, weakMagnitude: high }).catch(refused);
    }
}

HaylenPage.install(Module);
