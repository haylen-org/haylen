// Loads a Haylen app into the page: shows the splash of `haylen-splash.js` once its basic files arrived, checks what the browser supports, downloads the runtime with the manifests and the app domain of the protected release, or with `app.zip` in development, behind a real progress bar, and hands everything to the runtime, whose page side loads the web modules of the plugins.
// The tooling writes `config.json` next to this file with the name, the identifier, the transparency, the splash logo and backgrounds of `haylen.json`, the files of the release that download before the app starts and the size of every download, and `haylen-plugins.json` with the web modules of the plugins in load order, which it copies to `plugins/<id>/`, and names the service worker of the site in `config.json` when plugins add scripts to it.
var Module = {
    canvas: document.getElementById("canvas"),
    preRun: [],
    haylen: {},
};

class HaylenLoader {
    // How long the page waits before it opens again the stream of the build that the browser closed.
    static kBuildRetryMilliseconds = 1000;

    // The tooling names the configuration in the element of this script, so the page alone decides which build of the site it opens.
    static start() {
        new HaylenLoader(document.currentScript.dataset.config).load();
    }

    constructor(configuration) {
        this.configuration = configuration;
        this.splash = new HaylenSplash(document);
        this.address = new URLSearchParams(location.search);
        this.config = null;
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
            this.splash.fail("The app configuration could not be loaded.", String(error.message || error));
            return;
        }

        document.title = this.config.name;
        this.followTheme();

        HaylenLoader.step("The page loads the logo of the splash.");
        try {
            await this.showLogo();
        } catch (error) {
            this.splash.fail("The splash logo could not be loaded.", String(error.message || error));
            return;
        }

        this.splash.show();

        if (typeof WebAssembly !== "object") {
            this.splash.fail("This browser does not support WebAssembly, which this app needs.");
            return;
        }

        // The page shows the error screen of the runtime once the app runs, so only failures before that replace the splash, which fades out once the runtime ends it.
        try {
            this.splash.follow(Module.haylen, new URL(this.addressOf(this.runtimeScript()), document.baseURI).href);
            await this.startRuntime();
        } catch (error) {
            this.splash.fail("The app could not be loaded.", String(error.message || error));
        }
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
        const response = await HaylenLoader.request(this.configuration);
        const text = await response.text();
        try {
            return JSON.parse(text);
        } catch {
            throw new Error("The server answered the file \"config.json\" with something else, so the site is not whole there. Upload every file of the site again.");
        }
    }

    // Asks for a file of the site and names it when the server has none or never answers.
    static async request(url) {
        let response;
        try {
            response = await fetch(url);
        } catch (error) {
            throw HaylenLoader.interrupted(url, error);
        }

        if (!response.ok) {
            throw new Error("The file \"" + url + "\" could not be downloaded: The server answered " + (response.status + " " + response.statusText).trim() + ".");
        }

        return response;
    }

    // The browser tells only that a request failed, so the page adds which file it was and what the person can do.
    static interrupted(url, error) {
        return new Error("The file \"" + url + "\" could not be downloaded: " + error.message + ". Check the connection to the internet and load the page again.");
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

        const response = await HaylenLoader.request(address);
        const source = URL.createObjectURL(await response.blob());
        logo.alt = this.config.name;
        logo.src = source;
        await logo.decode();
        logo.hidden = false;
        icon.href = source;
    }

    // The runtime draws through WebGPU or WebGL2, whichever starts first, or tries first the one that `?graphicsApi=` names by the name the engine gives it, `webGpu` or `webGl2`. A browser with neither cannot run the app.
    async checkGraphics() {
        const adapter = navigator.gpu ? await navigator.gpu.requestAdapter().catch(() => null) : null;
        if (adapter === null && document.createElement("canvas").getContext("webgl2") === null) {
            throw new Error("This browser supports neither WebGPU nor WebGL2. Update it or turn on hardware acceleration to run this app.");
        }

        const requested = this.address.get("graphicsApi");
        if (requested) {
            Module.haylen.graphicsApi = requested;
        }
    }

    // Downloads one file into memory, counting what arrived into `received` at its place, and takes the length of the actual bytes as its total when the server tells it.
    async download(file, index, received, totals) {
        const response = await HaylenLoader.request(file.url);
        const length = Number(response.headers.get("Content-Length"));
        if (!response.headers.get("Content-Encoding") && length > 0) {
            totals[index] = length;
        }

        const reader = response.body.getReader();
        const chunks = [];
        for (;;) {
            const { done, value } = await reader.read().catch((error) => {
                throw HaylenLoader.interrupted(file.url, error);
            });
            if (done) {
                break;
            }

            chunks.push(value);
            received[index] += value.length;
            this.splash.progress({ loaded: received.reduce((sum, size) => sum + size, 0), total: totals.reduce((sum, size) => sum + size, 0) });
        }

        const bytes = new Uint8Array(received[index]);
        let offset = 0;
        for (const chunk of chunks) {
            bytes.set(chunk, offset);
            offset += chunk.length;
        }

        return bytes;
    }

    // Downloads every file into memory while one bar shows the progress of all of them. Compressed responses report their compressed length, so the sizes of `config.json` give the total whenever the length of the actual bytes is unknown.
    downloadAll(files) {
        const received = new Array(files.length).fill(0);
        const totals = files.map((file) => file.size || 0);
        return Promise.all(files.map((file, index) => this.download(file, index, received, totals)));
    }

    // The page side alone starts the Worker mode, and the runtime script holds both sides.
    runtimeScript() {
        return Module.haylen.hosting === "worker" ? "haylen-page.js" : "haylen.js";
    }

    // The splash shows why a script does not load or run.
    static loadScript(url) {
        const script = document.createElement("script");
        script.src = url;
        document.body.appendChild(script);
    }

    // A protected release downloads only its manifests and its app domain before the app starts, and the content streams in as the app needs it, while development downloads the zipped package. The runtime compiles the bytes of the module downloaded here, so the browser fetches it only once, and in the Worker mode the bytes go to the worker, which compiles them.
    async startRuntime() {
        const config = this.config;
        const compressed = config.wasmEncoding === "gzip";
        if (!compressed && config.wasmEncoding !== "identity") {
            throw new Error("The \"wasmEncoding\" of the file \"config.json\" is \"" + config.wasmEncoding + "\", which the page does not know. Write \"identity\" or \"gzip\".");
        }
        if (compressed && typeof DecompressionStream !== "function") {
            throw new Error("This browser cannot decompress the WebAssembly module. Update the browser to run this app.");
        }
        HaylenLoader.step("The page checks which graphics APIs the browser offers.");
        await this.checkGraphics();
        const files = config.release ? config.release.files.map((name) => ({ url: this.addressOf("app/" + name), size: config.sizes["app/" + name] })) : [{ url: this.addressOf("app.zip"), size: config.sizes["app.zip"] }];
        HaylenLoader.step("The page downloads the runtime and the files of the app.");
        const moduleFile = compressed ? "haylen.wasm.gz" : "haylen.wasm";
        const downloads = this.downloadAll([{ url: this.addressOf(moduleFile), size: config.sizes[moduleFile] }, ...files]);
        const [runtime, ...packageFiles] = await downloads;
        const decoded = compressed ? new Blob([runtime]).stream().pipeThrough(new DecompressionStream("gzip")) : null;
        const wasm = decoded === null ? runtime : new Uint8Array(await new Response(decoded).arrayBuffer().catch(() => {
            throw new Error("The file \"" + moduleFile + "\" arrived as something else than gzip data. Upload it again, and let the server send it without the header \"Content-Encoding\".");
        }));
        if (Module.haylen.hosting === "worker") {
            Module.wasmBinary = wasm;
        } else {
            Module.instantiateWasm = (imports, receive) => {
                WebAssembly.instantiate(wasm, imports).then(
                    (result) => receive(result.instance),
                    (error) => this.splash.fail("The app could not be loaded.", "The browser could not run the file \"" + moduleFile + "\": " + (error.message || error) + ". Update the browser, or upload every file of the site again."),
                );
            };
        }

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
        HaylenLoader.loadScript(this.addressOf(this.runtimeScript()));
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
