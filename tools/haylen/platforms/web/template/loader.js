// Loads a Haylen app into the page: shows the splash of `haylen-splash.js` once its basic files arrived, checks what the browser supports, downloads the runtime with the manifests and the app domain of the protected release, or with `app.zip` in development, behind a real progress bar, imports the web modules of the plugins, and hands everything to the runtime.
// The tooling writes `config.json` next to this file with the name, the identifier, the transparency, the splash logo and backgrounds of `haylen.json`, the files of the release that download before the app starts and the size of every download, and `haylen-plugins.json` with the web modules of the plugins in load order, which it copies to `plugins/<id>/`. The page scripts of the app load after this one, so they find `Module`.
var Module = {
    canvas: document.getElementById("canvas"),
    preRun: [],
    haylen: {},
};

class HaylenLoader {
    static start() {
        new HaylenLoader().load();
    }

    constructor() {
        this.splash = new HaylenSplash(document);
        this.address = new URLSearchParams(location.search);
        this.config = null;
        this.plugins = null;
    }

    async load() {
        // The address may ask with `?hosting=worker` for the Worker mode of the runtime, which runs the app in a dedicated worker, so a script of the app that never ends leaves the page answering.
        const hosting = this.address.get("hosting");
        if (hosting) {
            Module.haylen.hosting = hosting;
        }

        HaylenLoader.step("The page loads the configuration of the app.");
        try {
            [this.config, { plugins: this.plugins }] = await Promise.all([HaylenLoader.fetchJson("config.json"), HaylenLoader.fetchJson("haylen-plugins.json")]);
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
        this.splash.follow(Module.haylen);

        try {
            await this.startRuntime();
        } catch (error) {
            this.splash.fail("The app could not be loaded.", String(error.message || error));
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

    // The logo of the splash is optional: a page without `#splash-logo` shows the bar, the percentage and the loading text alone. A page with it downloads and decodes the logo before anything else, so the splash shows it from its first paint, and the icon of the page takes the same download.
    async showLogo() {
        const icon = document.querySelector("link[rel=icon]");
        const logo = this.splash.logo;
        const address = this.config.splash.logo;
        if (logo === null) {
            icon.href = address;
            return;
        }

        const response = await fetch(address);
        if (!response.ok) {
            throw new Error("The file \"" + address + "\" could not be downloaded: " + response.status + " " + response.statusText + ".");
        }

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
        const response = await fetch(file.url);
        if (!response.ok) {
            throw new Error("The file \"" + file.url + "\" could not be downloaded: " + response.status + " " + response.statusText + ".");
        }

        const length = Number(response.headers.get("Content-Length"));
        if (!response.headers.get("Content-Encoding") && length > 0) {
            totals[index] = length;
        }

        const reader = response.body.getReader();
        const chunks = [];
        for (;;) {
            const { done, value } = await reader.read();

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

    static loadScript(url) {
        return new Promise((resolve, reject) => {
            const script = document.createElement("script");
            script.src = url;
            script.onload = resolve;
            script.onerror = () => reject(new Error("The script \"" + url + "\" could not be loaded."));
            document.body.appendChild(script);
        });
    }

    static async fetchJson(url) {
        return (await fetch(url)).json();
    }

    // The web module of a plugin imports the module of a plugin it depends on as `haylen-plugin:<id>`, which this map of the page resolves to that module, so both share one instance of it. The page holds the map before it imports any module.
    static mapPlugins(plugins) {
        const imports = Object.fromEntries(plugins.map((plugin) => ["haylen-plugin:" + plugin.id, new URL(plugin.module, document.baseURI).href]));
        const map = document.createElement("script");
        map.type = "importmap";
        map.textContent = JSON.stringify({ imports });
        document.head.appendChild(map);
    }

    // Imports the module of a plugin, which exports its load function as its default export.
    static async importPlugin(plugin) {
        let module;
        try {
            module = await import(new URL(plugin.module, document.baseURI).href);
        } catch (error) {
            throw new Error("The plugin \"" + plugin.id + "\" could not be imported from \"" + plugin.module + "\": " + (error.message || error));
        }

        if (typeof module.default !== "function") {
            throw new Error("The plugin \"" + plugin.id + "\" does not export \"load(context)\" as the default export of \"" + plugin.module + "\".");
        }

        return { plugin, load: module.default };
    }

    // Loads the plugins in the order of `haylen-plugins.json`, which puts every plugin after the plugins it requires, once the runtime exists and before the app starts. Each load gets the context the runtime makes for the plugin and may return a promise, and a plugin that fails keeps the app from starting.
    loadPlugins(plugins) {
        Module.preRun.push(() => {
            HaylenLoader.step("The start of the app waits for the web modules of the plugins.");
            Module.addRunDependency("haylen-plugins");
            this.runPlugins(plugins);
        });
    }

    async runPlugins(plugins) {
        for (const { plugin, load } of plugins) {
            try {
                await load(Module.haylen.createPluginContext(plugin.id, plugin.parameters));
            } catch (error) {
                this.splash.fail("The plugin \"" + plugin.id + "\" could not be loaded.", String(error.message || error));
                return;
            }
        }

        HaylenLoader.step("The start of the app no longer waits for the web modules of the plugins.");
        Module.removeRunDependency("haylen-plugins");
    }

    // A protected release downloads only its manifests and its app domain before the app starts, and the content streams in as the app needs it, while development downloads the zipped package. The runtime compiles the bytes of the module downloaded here, so the browser fetches it only once, and in the Worker mode the bytes go to the worker, which compiles them.
    async startRuntime() {
        const config = this.config;
        const compressed = config.wasmEncoding === "gzip";
        if (!compressed && config.wasmEncoding !== "identity") {
            throw new Error("The WebAssembly encoding must be \"identity\" or \"gzip\".");
        }
        if (compressed && typeof DecompressionStream !== "function") {
            throw new Error("This browser cannot decompress the WebAssembly module. Update the browser to run this app.");
        }
        HaylenLoader.step("The page checks which graphics APIs the browser offers.");
        await this.checkGraphics();
        const files = config.release ? config.release.files.map((name) => ({ url: "app/" + name, size: config.sizes["app/" + name] })) : [{ url: "app.zip", size: config.sizes["app.zip"] }];
        HaylenLoader.mapPlugins(this.plugins);
        HaylenLoader.step("The page downloads the runtime and the files of the app.");
        const moduleFile = compressed ? "haylen.wasm.gz" : "haylen.wasm";
        const downloads = this.downloadAll([{ url: moduleFile, size: config.sizes[moduleFile] }, ...files]);
        const [plugins, [runtime, ...packageFiles]] = await Promise.all([Promise.all(this.plugins.map(HaylenLoader.importPlugin)), downloads]);
        const decoded = compressed ? new Blob([runtime]).stream().pipeThrough(new DecompressionStream("gzip")) : null;
        const wasm = decoded === null ? runtime : new Uint8Array(await new Response(decoded).arrayBuffer());
        if (Module.haylen.hosting === "worker") {
            Module.wasmBinary = wasm;
        } else {
            Module.instantiateWasm = (imports, receive) => {
                WebAssembly.instantiate(wasm, imports).then(
                    (result) => receive(result.instance),
                    (error) => this.splash.fail("The app could not be loaded.", String(error.message || error)),
                );
            };
        }

        if (config.release) {
            Module.haylen.release = { address: "app/", identifier: config.identifier, files: config.release.files.map((name, index) => ({ name, bytes: packageFiles[index] })) };
        } else {
            Module.haylen.packageData = packageFiles[0];
        }

        // Each `?argument=` of the address of the page is a launch argument of the app, in the order of the address.
        Module.haylen.arguments = this.address.getAll("argument");

        // A run of the app serves the page in development, connected to the server that pushes every saved file, while a site that the tooling builds has no such entry.
        if (config.development) {
            Module.haylen.development = true;
            Module.haylen.developmentServer = (location.protocol === "https:" ? "wss://" : "ws://") + location.host + config.development.path + "?token=" + encodeURIComponent(config.development.token);
        }

        this.loadPlugins(plugins);
        HaylenLoader.step("The page starts the runtime.");
        await HaylenLoader.loadScript(Module.haylen.hosting === "worker" ? "haylen-page.js" : "haylen.js");
    }
}

HaylenLoader.start();
