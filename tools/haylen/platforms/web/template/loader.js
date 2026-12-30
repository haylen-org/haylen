// Loads a Haylen app into the page: shows the splash of `haylen-splash.js` once its basic files arrived, checks what the browser supports, downloads the runtime with the manifests and the app domain of the protected release, or with `app.zip` in development, behind a real progress bar, and hands everything to the runtime, whose page side loads the web modules of the plugins.
// The tooling writes `config.json` next to this file with the name, the identifier, the transparency, the splash logo and backgrounds of `haylen.json`, the files of the release that download before the app starts and the size of every download, and `haylen-plugins.json` with the web modules of the plugins in load order, which it copies to `plugins/<id>/`, and names the service worker of the site in `config.json` when plugins add scripts to it.
var Module = {
    canvas: document.getElementById("canvas"),
    preRun: [],
    haylen: {},
};

// The files of the site, which the loader asks for again when a request fails for a reason that passes: a connection that dropped, a server that is busy or restarts, and a download that goes quiet.
class HaylenSiteFiles {
    static kTries = 5;
    // How long the page waits before it asks again. Each wait doubles the one before it.
    static kFirstWaitMilliseconds = 1000;
    // How long a request may bring nothing. A phone that changes its network may leave a connection open that never answers again.
    static kQuietMilliseconds = 30000;
    // The answers of a server that may serve the same file a moment later.
    static kPassingStatuses = [408, 425, 429, 500, 502, 503, 504];
    // The tries of one file that fail before the person hears that the connection is slow, since a connection that dropped once is back before anyone reads a word.
    static kQuietTries = 2;

    // Calls `onSlow` with whether a file needs more tries than `kQuietTries`, whenever that changes.
    constructor(onSlow) {
        this.onSlow = onSlow;
        this.slow = 0;
    }

    // Runs one try after another until one works, a failure that does not pass ends them or the last one failed.
    async retry(attempt) {
        let told = false;
        try {
            for (let tries = 1; ; ++tries) {
                try {
                    return await attempt();
                } catch (error) {
                    if (!(error instanceof HaylenDownloadError) || !error.passing || tries === HaylenSiteFiles.kTries) {
                        throw error;
                    }

                    if (tries === HaylenSiteFiles.kQuietTries) {
                        told = true;
                        this.follow(1);
                    }

                    await HaylenSiteFiles.wait(error, tries);
                }
            }
        } finally {
            if (told) {
                this.follow(-1);
            }
        }
    }

    // Several files may be slow at once, and the last one that arrives ends it.
    follow(change) {
        const slow = this.slow > 0;
        this.slow += change;
        if (this.slow > 0 !== slow) {
            this.onSlow(!slow);
        }
    }

    static async wait(error, tries) {
        const wait = HaylenSiteFiles.kFirstWaitMilliseconds * 2 ** (tries - 1);
        console.warn(error.message + " The page tries again in " + wait / 1000 + " s.");
        await new Promise((resolve) => setTimeout(resolve, wait));
    }

    // Downloads a file and returns what `read` makes of its response, by default its bytes. Each try hands its response to `begin` and every part that arrives to `receive`, and starts from the first byte. The `priority` tells the browser what goes first.
    download(url, options = {}) {
        return this.retry(() => HaylenSiteFiles.attempt(url, options));
    }

    // The response goes to `read` as the browser gave it, since a browser keeps the compiled code of a module only for a response of its own, and a copy of it tells what arrived.
    static async attempt(url, { begin = () => undefined, receive = () => undefined, read = (response) => response.arrayBuffer(), priority = "auto" }) {
        const abort = new AbortController();
        let quiet = null;
        const listen = () => {
            clearTimeout(quiet);
            quiet = setTimeout(() => abort.abort(new Error("The server went quiet")), HaylenSiteFiles.kQuietMilliseconds);
        };

        try {
            listen();
            const response = await fetch(url, { signal: abort.signal, priority });
            if (!response.ok) {
                const status = (response.status + " " + response.statusText).trim();
                throw new HaylenDownloadError("The file \"" + url + "\" could not be downloaded: The server answered " + status + ".", HaylenSiteFiles.kPassingStatuses.includes(response.status));
            }

            begin(response);
            const reader = response.clone().body.getReader();
            const reading = Promise.allSettled([read(response)]);
            for (;;) {
                listen();
                const { done, value } = await reader.read();
                if (done) {
                    break;
                }

                receive(value);
            }

            clearTimeout(quiet);
            const [result] = await reading;
            if (result.status === "rejected") {
                throw result.reason;
            }

            return result.value;
        } catch (error) {
            throw error instanceof HaylenDownloadError ? error : new HaylenDownloadError("The file \"" + url + "\" could not be downloaded: " + error.message + ".", true);
        } finally {
            clearTimeout(quiet);
        }
    }

    // Runs a script of the site. The element of the script hears a script that did not load, and the splash hears one that the browser cannot run.
    loadScript(url) {
        return this.retry(
            () =>
                new Promise((resolve, reject) => {
                    const script = document.createElement("script");
                    script.src = url;
                    script.onload = () => resolve();
                    script.onerror = () => {
                        script.remove();
                        reject(new HaylenDownloadError("The script \"" + url + "\" could not be downloaded.", true));
                    };
                    document.body.appendChild(script);
                }),
        );
    }
}

// A file of the site that did not arrive. A `passing` failure may be gone a moment later.
class HaylenDownloadError extends Error {
    constructor(message, passing) {
        super(message);
        this.passing = passing;
    }
}

class HaylenLoader {
    // How long the page waits before it opens again the stream of the build that the browser closed.
    static kBuildRetryMilliseconds = 1000;

    static kSlow = "The connection is slow. The app is still downloading.";

    // The tooling names the configuration in the element of this script, so the page alone decides which build of the site it opens.
    static start() {
        new HaylenLoader(document.currentScript.dataset.config).load();
    }

    constructor(configuration) {
        this.configuration = configuration;
        this.splash = new HaylenSplash(document);
        this.files = new HaylenSiteFiles((slow) => this.splash.tell(slow ? HaylenLoader.kSlow : ""));
        this.address = new URLSearchParams(location.search);
        this.config = null;
        // What the page downloaded itself, which the bar goes on from once the runtime downloads the content that the app needs before it starts.
        this.downloaded = { loaded: 0, total: 0 };
        // The bytes of that content, which depend on the graphics API that the page opens.
        this.contentBytes = 0;
    }

    async load() {
        // The address may ask with `?hosting=worker` for the Worker mode of the runtime, which runs the app in a dedicated worker, so a script of the app that never ends leaves the page answering.
        const hosting = this.address.get("hosting");
        if (hosting) {
            Module.haylen.hosting = hosting;
        }

        HaylenLoader.step("The page loads the configuration of the app.");
        try {
            this.config = await this.readConfig();
        } catch (error) {
            this.fail("The app configuration could not be loaded.", error);
            return;
        }

        // Until the page knows its graphics API, the bar counts the larger content, so it only ever goes ahead.
        this.contentBytes = Math.max(0, ...Object.values(this.config.release?.content ?? {}));
        document.title = this.config.name;
        this.followTheme();

        if (typeof WebAssembly !== "object") {
            this.splash.fail("This browser does not support WebAssembly, which this app needs.");
            return;
        }

        // The large files start right behind the logo, since each one that waited for an answer of the server or of the graphics driver would arrive later by it.
        HaylenLoader.step("The page loads the logo of the splash.");
        const logo = this.showLogo();
        const graphics = this.checkGraphics();
        const downloads = this.downloadStart();
        for (const started of [graphics, downloads]) {
            started.catch(() => undefined);
        }

        try {
            await logo;
        } catch (error) {
            this.fail("The splash logo could not be loaded.", error);
            return;
        }

        this.splash.show();

        // The page shows the error screen of the runtime once the app runs, so only failures before that replace the splash, which fades out once the runtime ends it.
        try {
            this.splash.follow(Module.haylen, new URL(this.addressOf(this.runtimeScript()), document.baseURI).href, this.downloaded);
            await graphics;
            await this.startRuntime(await downloads);
        } catch (error) {
            this.fail("The app could not be loaded.", error);
        }
    }

    // Shows why the start ended. A person whose connection dropped reads what to do in the place of the name of the step.
    fail(message, error) {
        const passing = error instanceof HaylenDownloadError && error.passing;
        this.splash.fail(passing ? "The app did not finish downloading. Check your connection to the internet and try again." : message, String(error.message || error));
    }

    // The address of a file of the site. The `config.json` of a release names an address for every file, which changes with its content, so a browser that visited an earlier build takes no file of it from its cache. The site of a run in development names none, and its page loads the files by their names.
    addressOf(name) {
        const addresses = this.config.addresses;
        if (addresses === undefined) {
            return name;
        }

        if (!Object.hasOwn(addresses, name)) {
            throw new Error("The file \"config.json\" of the site names no address of \"" + name + "\". Build the app again and upload every file of the site.");
        }

        return addresses[name];
    }

    // Many servers answer the address of a file that they lack with a page of theirs, and some with the status of a success.
    async readConfig() {
        const text = await this.files.download(this.configuration, { read: (response) => response.text() });
        try {
            return JSON.parse(text);
        } catch {
            throw new Error("The server answered the file \"config.json\" with something else, so the site is not whole there. Upload every file of the site again.");
        }
    }

    // A transparent app lets the page behind its canvas show through, so only the splash keeps the background of `haylen.json`, which has a dark variant while the system uses dark colors.
    followTheme() {
        const splash = this.config.splash;
        const dark = matchMedia("(prefers-color-scheme: dark)");
        const update = () => this.splash.setBackground(splash.darkBackground && dark.matches ? splash.darkBackground : splash.background, this.config.transparent);
        update();

        if (splash.darkBackground) {
            dark.addEventListener("change", update);
        }
    }

    // Tells the console each step of the start at the level of debug messages, so the log of a page whose app never starts names the step it stopped at, while the console of a browser shows them only when a person asks for its verbose messages.
    static step(sentence) {
        console.debug(sentence);
    }

    // The logo of the splash is optional: a page without `#splash-logo` shows the bar, the percentage and the loading text alone. A page with it downloads and decodes the logo before anything else, so the splash shows it from its first paint, and an empty icon of the page takes the same download, while a page with an icon of its own keeps it.
    async showLogo() {
        const icon = document.querySelector("link[rel=icon][href='data:,']") ?? document.createElement("link");
        const logo = this.splash.logo;
        const address = this.addressOf(this.config.splash.logo);
        if (logo === null) {
            icon.href = address;
            return;
        }

        const source = URL.createObjectURL(await this.files.download(address, { read: (response) => response.blob(), priority: "high" }));
        logo.alt = this.config.name;
        logo.src = source;
        await logo.decode();
        logo.hidden = false;
        icon.href = source;
    }

    // The runtime draws through WebGPU or WebGL2, whichever starts first, or tries first the one that `?graphicsApi=` names by the name the engine gives it, `webGpu` or `webGl2`. A browser with neither cannot run the app.
    async checkGraphics() {
        HaylenLoader.step("The page checks which graphics APIs the browser offers.");
        const adapter = navigator.gpu ? await navigator.gpu.requestAdapter().catch(() => null) : null;
        if (adapter === null && document.createElement("canvas").getContext("webgl2") === null) {
            throw new Error("This browser supports neither WebGPU nor WebGL2. Update it or turn on hardware acceleration to run this app.");
        }

        const requested = this.address.get("graphicsApi");
        if (requested) {
            Module.haylen.graphicsApi = requested;
        }

        const content = this.config.release?.content;
        if (content !== undefined) {
            this.contentBytes = content[adapter === null || requested === "webGl2" ? "webGl2" : "webGpu"];
        }
    }

    // Downloads one file, counting what arrived into `received` at its place, and takes the length of the actual bytes as its total when the server tells it.
    download({ url, read }, index, received, totals) {
        const begin = (response) => {
            received[index] = 0;
            const length = Number(response.headers.get("Content-Length"));
            if (!response.headers.get("Content-Encoding") && length > 0) {
                totals[index] = length;
            }
        };
        const receive = (chunk) => {
            received[index] += chunk.length;
            this.downloaded.loaded = received.reduce((sum, size) => sum + size, 0);
            this.downloaded.total = totals.reduce((sum, size) => sum + size, 0);
            this.splash.progress({ loaded: this.downloaded.loaded, total: this.downloaded.total + this.contentBytes });
        };
        return this.files.download(url, { begin, receive, read, priority: "low" });
    }

    // Downloads every file while one bar shows the progress of all of them and of the content that the runtime brings after them. Compressed responses report their compressed length, so the sizes of `config.json` give the total whenever the length of the actual bytes is unknown.
    downloadAll(files) {
        const received = new Array(files.length).fill(0);
        const totals = files.map((file) => file.size || 0);
        return Promise.all(files.map((file, index) => this.download(file, index, received, totals)));
    }

    // Compiles the module while it downloads. A response of the server goes to the browser as it is, so the browser keeps the compiled code for the next visit, while one of another type, as some servers answer, and one whose gzip data the page unpacks compile the same way without that.
    static async compile(response, name) {
        const type = { "Content-Type": "application/wasm" };
        const compressed = name.endsWith(".gz");
        const plain = (response.headers.get("Content-Type") ?? "").trim().toLowerCase() === type["Content-Type"];
        const module = compressed ? new Response(response.body.pipeThrough(new DecompressionStream("gzip")), { headers: type }) : plain ? response : new Response(response.body, { headers: type });
        try {
            return await WebAssembly.compileStreaming(module);
        } catch (error) {
            if (compressed && !(error instanceof WebAssembly.CompileError)) {
                throw new HaylenDownloadError("The file \"" + name + "\" arrived as something else than gzip data. Upload it again, and let the server send it without the header \"Content-Encoding\".", false);
            }

            throw new HaylenDownloadError("The browser could not run the file \"" + name + "\": " + error.message + ". Update the browser, or upload every file of the site again.", false);
        }
    }

    // Downloads what the runtime loads by itself as it starts, next to the module, so the browser has these files in its cache then, and a request that fails is asked again here, since the runtime asks once.
    cacheScripts() {
        const scripts = Module.haylen.hosting === "worker" ? ["haylen-page.js", "haylen-worker.js", "haylen.js"] : ["haylen.js"];
        return Promise.all([...scripts, "haylen-plugins.json"].map((name) => this.files.download(this.addressOf(name))));
    }

    // The page side alone starts the Worker mode, and the runtime script holds both sides.
    runtimeScript() {
        return Module.haylen.hosting === "worker" ? "haylen-page.js" : "haylen.js";
    }

    // A protected release downloads only its manifests and its app domain before the app starts, and the content streams in as the app needs it, while development downloads the zipped package.
    async downloadStart() {
        const config = this.config;
        const compressed = config.wasmEncoding === "gzip";
        if (!compressed && config.wasmEncoding !== "identity") {
            throw new Error("The \"wasmEncoding\" of the file \"config.json\" is \"" + config.wasmEncoding + "\", which the page does not know. Write \"identity\" or \"gzip\".");
        }
        if (compressed && typeof DecompressionStream !== "function") {
            throw new Error("This browser cannot decompress the WebAssembly module. Update the browser to run this app.");
        }

        HaylenLoader.step("The page downloads the runtime and the files of the app.");
        const files = config.release ? config.release.files.map((name) => ({ url: this.addressOf("app/" + name), size: config.sizes["app/" + name] })) : [{ url: this.addressOf("app.zip"), size: config.sizes["app.zip"] }];
        const moduleFile = compressed ? "haylen.wasm.gz" : "haylen.wasm";
        const module = { url: this.addressOf(moduleFile), size: config.sizes[moduleFile], read: (response) => HaylenLoader.compile(response, moduleFile) };
        const [downloaded] = await Promise.all([this.downloadAll([module, ...files]), this.cacheScripts()]);
        return downloaded;
    }

    // Hands the runtime the module that compiled as it downloaded and the files of the app, on the page and in the Worker mode alike.
    async startRuntime([compiled, ...packageFiles]) {
        const config = this.config;
        Module.haylen.wasmModule = compiled;
        if (config.release) {
            Module.haylen.release = { address: "app/", identifier: config.identifier, files: config.release.files.map((name, index) => ({ name, bytes: packageFiles[index] })) };
        } else {
            Module.haylen.packageData = packageFiles[0];
        }

        // A browser gives every page of an origin the same databases, so two apps in two folders of one domain keep their data apart, and neither waits for the tab of the other.
        Module.haylen.storageNamespace = config.identifier;

        // The page loads the database of every app group of the app before it starts.
        if (config.appGroups) {
            Module.haylen.appGroups = config.appGroups;
        }

        Module.haylen.takeBrowserKeys = config.takeBrowserKeys === true;

        // Each `?argument=` of the address of the page is a launch argument of the app, in the order of the address.
        Module.haylen.arguments = this.address.getAll("argument");

        // A run of the app serves the page in development, connected to the server that pushes every saved file, with the development environment of the plugins, while a site that the tooling builds has no such entry.
        if (config.development) {
            Module.haylen.development = true;
            Module.haylen.developmentServer = (location.protocol === "https:" ? "wss://" : "ws://") + location.host + config.development.path + "?token=" + encodeURIComponent(config.development.token);
            Module.haylen.environment = config.development.environment;
            this.followBuild();
        }

        // The page side of the runtime loads the web modules of the plugins of the list before the app starts, and registers the service worker of a site whose plugins add scripts to it.
        Module.haylen.pluginList = this.addressOf("haylen-plugins.json");
        Module.haylen.addresses = config.addresses;
        if (config.serviceWorker) {
            Module.haylen.serviceWorker = config.serviceWorker;
        }
        HaylenLoader.step("The page starts the runtime.");
        await this.files.loadScript(this.addressOf(this.runtimeScript()));
    }

    // In a run of the app in development, the page follows the build of the site that the run serves. Once a native part of the app changed and the site built again, the server of the new build tells the page, which loads again with the same address, so the new build plays in development as the old one did.
    followBuild() {
        const development = this.config.development;
        const events = new EventSource(development.buildEvents + "?build=" + encodeURIComponent(development.build));
        events.addEventListener("reload", () => location.reload());
        events.addEventListener("error", () => this.retryBuild(events));
    }

    // A browser connects again to a stream that ended, while the site builds again, until the server of the new build answers. A browser that gives up on it instead closes it, and the page then opens it again.
    retryBuild(events) {
        if (events.readyState === EventSource.CLOSED) {
            setTimeout(() => this.followBuild(), HaylenLoader.kBuildRetryMilliseconds);
        }
    }
}

HaylenLoader.start();
