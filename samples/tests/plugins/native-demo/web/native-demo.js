// Web part of the Native Demo plugin, built on the DOM alone, with the simulations of SDKs in `simulations.js` and what both share in `demo-shared.js`. The page imports this module before the runtime starts and calls `start` of the class that it exports with the context of the plugin.
import NativeBase from "haylen-plugin:native-base";
import { NativeDemoShared } from "./demo-shared.js";
import { NativeDemoSimulations } from "./simulations.js";

// The picture of the demo, a small island with a palm and its coconuts under the sun and two clouds, in a sea with waves, in fractions of the width and the height of the canvas, the same on every platform. Every shape has the outline of the art, the sun a soft halo, the sand and the leaves a lighter highlight and the island a shadow on the water. The video moves the waves and floats the sun with the time in seconds.
export class NativeDemoPicture {
    static kColors = {
        ink: "#1e1b33",
        skyTop: "#6cc6f5",
        skyLow: "#cff1ff",
        seaTop: "#2fb3c4",
        seaLow: "#1e8fa6",
        sun: "#ffc93c",
        sunLight: "#ffe89a",
        halo: "rgba(255, 250, 225, 0.45)",
        cloud: "#ffffff",
        shadow: "rgba(30, 27, 51, 0.18)",
        sand: "#f3d58d",
        sandLight: "#fbe8b6",
        grass: "#7bc74d",
        trunk: "#a86a3d",
        leaf: "#5db33c",
        leafLight: "#8fd45e",
        coconut: "#6b4423",
    };
    static kLeafAngles = [-0.45, 0.4, 2.75, 3.55];
    // Each cloud is three circles, with the x and y of their centers in fractions of the width and the height and their radius in fractions of the height.
    static kClouds = [
        [[0.14, 0.22, 0.06], [0.19, 0.17, 0.08], [0.245, 0.22, 0.06]],
        [[0.56, 0.15, 0.05], [0.6, 0.12, 0.065], [0.64, 0.15, 0.05]],
    ];
    static kCoconuts = [[0.41, 0.33], [0.435, 0.335]];

    // Fills an ellipse over the outline of the art, a stroke twice as wide as the outline whose inner half the fill covers.
    static outlinedEllipse(context, x, y, radiusX, radiusY, angle, outline, fill) {
        context.beginPath();
        context.ellipse(x, y, radiusX, radiusY, angle, 0, Math.PI * 2);
        context.lineWidth = outline * 2;
        context.strokeStyle = NativeDemoPicture.kColors.ink;
        context.stroke();
        context.fillStyle = fill;
        context.fill();
    }

    static filledEllipse(context, x, y, radiusX, radiusY, angle, fill) {
        context.beginPath();
        context.ellipse(x, y, radiusX, radiusY, angle, 0, Math.PI * 2);
        context.fillStyle = fill;
        context.fill();
    }

    // A cloud strokes the outlines of all its circles before it fills them, so one outline goes around the whole cloud.
    static drawCloud(context, circles, width, height, outline) {
        for (const pass of ["stroke", "fill"]) {
            for (const [x, y, radius] of circles) {
                context.beginPath();
                context.arc(x * width, y * height, radius * height, 0, Math.PI * 2);
                if (pass === "stroke") {
                    context.lineWidth = outline * 2;
                    context.strokeStyle = NativeDemoPicture.kColors.ink;
                    context.stroke();
                } else {
                    context.fillStyle = NativeDemoPicture.kColors.cloud;
                    context.fill();
                }
            }
        }
    }

    static drawSkyAndSea(context, width, height, horizon) {
        const colors = NativeDemoPicture.kColors;
        const sky = context.createLinearGradient(0, 0, 0, horizon);
        sky.addColorStop(0, colors.skyTop);
        sky.addColorStop(1, colors.skyLow);
        context.fillStyle = sky;
        context.fillRect(0, 0, width, horizon);
        const sea = context.createLinearGradient(0, horizon, 0, height);
        sea.addColorStop(0, colors.seaTop);
        sea.addColorStop(1, colors.seaLow);
        context.fillStyle = sea;
        context.fillRect(0, horizon, width, height - horizon);
    }

    static drawWaves(context, width, height, horizon, seconds) {
        const spacing = 0.2 * width;
        context.strokeStyle = "rgba(255, 255, 255, 0.6)";
        context.lineWidth = 0.014 * height;
        context.lineCap = "round";
        for (let row = 0; row < 3; row++) {
            const waveY = horizon + (0.12 + 0.12 * row) * height;
            const shift = (seconds * 0.06 * width * (1 + 0.5 * row) + 0.07 * width * row) % spacing;
            for (let start = shift - spacing; start < width; start += spacing) {
                context.beginPath();
                context.moveTo(start + 0.01 * width, waveY);
                context.lineTo(start + 0.1 * width, waveY);
                context.stroke();
            }
        }
    }

    static drawIsland(context, width, height, outline) {
        const colors = NativeDemoPicture.kColors;
        const outlined = NativeDemoPicture.outlinedEllipse;
        const filled = NativeDemoPicture.filledEllipse;
        filled(context, 0.36 * width, 0.69 * height, 0.24 * width, 0.05 * height, 0, colors.shadow);
        outlined(context, 0.36 * width, 0.64 * height, 0.22 * width, 0.085 * height, 0, outline, colors.sand);
        filled(context, 0.24 * width, 0.675 * height, 0.05 * width, 0.013 * height, 0, colors.sandLight);
        outlined(context, 0.36 * width, 0.6 * height, 0.15 * width, 0.05 * height, 0, outline, colors.grass);
        const crownX = 0.42 * width;
        const crownY = 0.3 * height;
        context.beginPath();
        context.moveTo(0.38 * width, 0.6 * height);
        context.lineTo(crownX, crownY);
        context.lineWidth = 0.03 * height + outline * 2;
        context.strokeStyle = colors.ink;
        context.stroke();
        context.lineWidth = 0.03 * height;
        context.strokeStyle = colors.trunk;
        context.stroke();
        for (const angle of NativeDemoPicture.kLeafAngles) {
            const leafX = crownX + Math.cos(angle) * 0.085 * width;
            const leafY = crownY + Math.sin(angle) * 0.085 * width;
            outlined(context, leafX, leafY, 0.09 * width, 0.028 * height, angle, outline, colors.leaf);
            filled(context, leafX, leafY, 0.07 * width, 0.008 * height, angle, colors.leafLight);
        }

        for (const [x, y] of NativeDemoPicture.kCoconuts) {
            outlined(context, x * width, y * height, 0.025 * height, 0.025 * height, 0, outline, colors.coconut);
        }
    }

    static draw(canvas, seconds) {
        const context = canvas.getContext("2d");
        const width = canvas.width;
        const height = canvas.height;
        const horizon = 0.6 * height;
        const outline = 0.012 * height;
        const colors = NativeDemoPicture.kColors;
        NativeDemoPicture.drawSkyAndSea(context, width, height, horizon);

        const sunY = 0.26 * height + 0.02 * height * Math.sin(seconds * 1.2);
        NativeDemoPicture.filledEllipse(context, 0.8 * width, sunY, 0.17 * height, 0.17 * height, 0, colors.halo);
        NativeDemoPicture.outlinedEllipse(context, 0.8 * width, sunY, 0.12 * height, 0.12 * height, 0, outline, colors.sun);
        NativeDemoPicture.filledEllipse(context, 0.78 * width, sunY - 0.02 * height, 0.07 * height, 0.07 * height, 0, colors.sunLight);
        for (const cloud of NativeDemoPicture.kClouds) {
            NativeDemoPicture.drawCloud(context, cloud, width, height, outline);
        }

        NativeDemoPicture.drawWaves(context, width, height, horizon, seconds);
        NativeDemoPicture.drawIsland(context, width, height, outline);
    }
}

// The native views of the demo that the nodes `nativeView` of the GUIs show: `video`, the moving island drawn into a canvas, which a node of the `layered` mode shows as the element and a node of the `stream` mode as the frames of a video stream, and `page`, a page of the plugin in a frame, which shows only in the `layered` mode. A tap on either view sends the event `tapped`.
export class NativeDemoViews {
    static add(context) {
        context.views.add("video", (request) => NativeDemoViews.video(request));
        context.views.add("page", (request) => NativeDemoViews.page(request));
    }

    // The island moves while the view shows, and its node hears every tap with where it landed in fractions of the view.
    static video(request) {
        const canvas = Object.assign(document.createElement("canvas"), { width: 640, height: 360 });
        const animation = { frame: 0, timer: null };
        const play = () => {
            NativeDemoPicture.draw(canvas, animation.frame++ / NativeDemoShared.kFramesPerSecond);
            if (request.stream !== null) {
                request.stream.push(canvas);
            }
        };
        const setVisible = (visible) => {
            clearInterval(animation.timer);
            animation.timer = visible ? setInterval(play, 1000 / NativeDemoShared.kFramesPerSecond) : null;
        };
        setVisible(true);
        play();

        const view = { setVisible, release: () => setVisible(false) };
        if (request.mode === "stream") {
            view.pointer = (event) => event.phase === "up" && request.emit("tapped", { mode: request.mode });
            return view;
        }

        canvas.style.display = "block";
        canvas.addEventListener("click", () => request.emit("tapped", { mode: request.mode }));
        view.element = canvas;
        return view;
    }

    // The page lies on the same origin, so the module counts the taps on its button.
    static page(request) {
        if (request.mode !== "layered") {
            throw NativeDemoShared.failure('The view "page" shows only in the layered mode, since a page cannot read the pixels of a frame.', "unsupported");
        }

        const frame = document.createElement("iframe");
        frame.src = new URL("view.html", import.meta.url).href;
        frame.title = "A page of the native demo";
        frame.style.border = "0";
        frame.style.display = "block";
        const taps = { count: 0 };
        frame.addEventListener("load", () => {
            frame.contentDocument.getElementById("tap").addEventListener("click", () => {
                taps.count += 1;
                request.emit("tapped", { mode: request.mode, count: taps.count });
            });
            request.emit("loaded", { title: frame.contentDocument.title });
        });
        return { element: frame };
    }
}

// The Native Demo plugin on the web, which holds what an app of the page left running, so the next app ends it.
export class NativeDemo {
    static kToneRate = 44100;
    static kLargestImage = 2048;

    constructor(context) {
        this.context = context;
        this.video = { stream: context.openVideoStream("island"), canvas: null, timer: null, frame: 0 };
        this.tone = { stream: context.openAudioStream("tone", { sampleRate: NativeDemo.kToneRate, channels: 1 }), timer: null };
        this.bursts = null;
        this.ticker = null;
        this.ticks = 0;
        this.frames = 0;
        this.banner = null;
        this.bannerElement = null;
        this.bannerState = null;
        this.bannerTaps = 0;
        this.lastError = null;
        this.simulations = new NativeDemoSimulations(context);
    }

    // Counts the primes below the limit in slices, yielding to the page between them, since the web runtime has one thread.
    static async countPrimes(limit) {
        const composite = new Uint8Array(Math.max(limit, 0));
        let count = 0;
        for (let number = 2; number < limit; ++number) {
            if (number % 20000 === 0) {
                await new Promise((resolve) => setTimeout(resolve, 0));
            }

            if (composite[number]) {
                continue;
            }

            count += 1;
            for (let multiple = number * number; multiple < limit; multiple += number) {
                composite[multiple] = 1;
            }
        }

        return count;
    }

    // The colors of a frame of the camera that the demo simulates, which move with the index of the frame, the same on every platform.
    static fillFrame(pixels, width, height, index) {
        for (let y = 0; y < height; ++y) {
            for (let x = 0; x < width; ++x) {
                const offset = (y * width + x) * 4;
                pixels[offset] = Math.floor((x * 255) / width) + index * 3;
                pixels[offset + 1] = Math.floor((y * 255) / height) + index * 2;
                pixels[offset + 2] = Math.floor((x + y + index * 4) / 2);
                pixels[offset + 3] = 255;
            }
        }
    }

    static isImageSize(width, height) {
        return Number.isInteger(width) && Number.isInteger(height) && width >= 1 && height >= 1 && width <= NativeDemo.kLargestImage && height <= NativeDemo.kLargestImage;
    }

    // Draws the picture on a canvas and encodes it as a PNG file with `toBlob`.
    static generatedImage(width, height) {
        return new Promise((resolve, reject) => {
            if (!(width >= 1 && height >= 1 && width <= NativeDemo.kLargestImage && height <= NativeDemo.kLargestImage)) {
                reject(NativeDemoShared.failure('The method "generatedImage" needs a width and a height from 1 to 2048.', "invalidParams"));
                return;
            }

            const canvas = document.createElement("canvas");
            canvas.width = width;
            canvas.height = height;
            NativeDemoPicture.draw(canvas, 0);
            canvas.toBlob(async (blob) => resolve({ png: new Uint8Array(await blob.arrayBuffer()), width, height, drawnWith: 'a canvas and "toBlob"', language: NativeDemoShared.kLanguage }), "image/png");
        });
    }

    static bannerColor(parameters) {
        if (!/^#[0-9A-Fa-f]{6}$/.test(parameters.bannerColor)) {
            throw NativeDemoShared.failure('The parameter "bannerColor" must be a color as "#RRGGBB", not "' + parameters.bannerColor + '".', "invalidColor");
        }

        return parameters.bannerColor;
    }

    // The colored bar with the greeting and a Tap button, which the overlay places over the canvas. Clicks outside the bar reach the app.
    static createBanner(parameters, tapped) {
        const bar = document.createElement("div");
        bar.style.cssText = "display:flex;align-items:center;gap:12px;padding:0 8px 0 16px;border-radius:10px;color:#fff;font:600 16px system-ui,sans-serif;background:" + NativeDemo.bannerColor(parameters);
        const label = document.createElement("span");
        label.textContent = parameters.greeting;
        label.style.cssText = "flex:1;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;";
        const button = document.createElement("button");
        button.textContent = "Tap";
        button.style.cssText = "font:600 15px system-ui,sans-serif;padding:8px 16px;border:0;border-radius:8px;background:#fff;color:#1d3557;cursor:pointer;";
        button.addEventListener("click", tapped);
        // The button leaves the focus, and so the keyboard, with the app, like the views over the app on the other platforms.
        button.addEventListener("mousedown", (event) => event.preventDefault());
        bar.append(label, button);
        return bar;
    }

    // A modal dialog over the whole page with a title, a line of text and a Close button. Escape closes it too, and it resolves once it closed.
    static showScreen(title, color) {
        return new Promise((resolve) => {
            const dialog = document.createElement("dialog");
            dialog.style.cssText = "width:100vw;height:100vh;max-width:none;max-height:none;margin:0;border:0;padding:0;color:#fff;font:18px system-ui,sans-serif;background:" + color;
            const column = document.createElement("div");
            column.style.cssText = "height:100%;display:flex;flex-direction:column;align-items:center;justify-content:center;gap:24px;text-align:center;padding:32px;box-sizing:border-box;";
            const heading = document.createElement("h1");
            heading.textContent = title;
            heading.style.cssText = "margin:0;font:700 40px system-ui,sans-serif;";
            const detail = document.createElement("p");
            detail.textContent = "This modal element covers the app, which stands still and stays silent until Close ends the cover.";
            detail.style.margin = "0";
            const close = document.createElement("button");
            close.textContent = "Close";
            close.style.cssText = "font:600 18px system-ui,sans-serif;padding:12px 32px;border:0;border-radius:10px;background:#fff;color:#1d3557;cursor:pointer;";
            close.addEventListener("click", () => dialog.close());
            column.append(heading, detail, close);
            dialog.append(column);
            dialog.addEventListener("close", () => {
                dialog.remove();
                resolve();
            });
            document.body.append(dialog);
            dialog.showModal();
            close.focus();
        });
    }

    // The confirm screen of the plugin, a page next to this module that shows in a popup or replaces the page of the app for a redirect.
    static screenPage(mode, params, screen, extra) {
        const page = new URL("screen.html", import.meta.url);
        page.search = new URLSearchParams({ mode, token: screen.token, title: params.title || "Native Demo", question: params.question || "", ...extra }).toString();
        return page.href;
    }

    // A page that comes back from the redirect screen carries the answer and the token of the screen in its address, which end the screen that the redirect left. The address loses both, so a reload shows the app alone.
    static finishRedirect(screen) {
        const address = new URL(location.href);
        const answer = address.searchParams.get("nativeDemoAnswer");
        if (answer !== null && address.searchParams.get("nativeDemoScreen") === screen.token) {
            screen.resolve({ confirmed: answer === "confirmed", via: "redirect", language: NativeDemoShared.kLanguage });
        } else {
            screen.reject(NativeDemoShared.failure("The page came back without the answer of the screen.", "cancelled"));
        }

        address.searchParams.delete("nativeDemoAnswer");
        address.searchParams.delete("nativeDemoScreen");
        history.replaceState(history.state, "", address.href);
    }

    // Lets the person pick a file with a file input. The browser opens the chooser only while a click, a tap or a key press of the person is recent.
    static pickFile() {
        return new Promise((resolve, reject) => {
            if (navigator.userActivation && !navigator.userActivation.isActive) {
                reject(NativeDemoShared.failure("The browser opens a file chooser only right after a click, a tap or a key press.", "noUserGesture"));
                return;
            }

            const input = document.createElement("input");
            input.type = "file";
            input.addEventListener("change", () => resolve(input.files.length > 0 ? { name: input.files[0].name } : null));
            input.addEventListener("cancel", () => resolve(null));
            input.click();
        });
    }

    stopTicking() {
        clearInterval(this.ticker);
        this.ticker = null;
    }

    stopVideo() {
        clearInterval(this.video.timer);
        this.video.timer = null;
    }

    stopTone() {
        clearInterval(this.tone.timer);
        this.tone.timer = null;
    }

    stopBursts() {
        clearInterval(this.bursts);
        this.bursts = null;
    }

    addHandlers() {
        const context = this.context;
        const language = NativeDemoShared.kLanguage;
        context.addHandler("echo", (params) => ({ echo: params.value === undefined ? null : params.value, thread: "main", language }));
        context.addHandler("echoBytes", (params) => NativeDemo.echoBytes(params));
        context.addHandler("generatedImage", (params) => NativeDemo.generatedImage(params.width, params.height));
        context.addHandler("captureFrame", (params) => this.captureFrame(params));
        context.addHandler("checksumView", (params) => this.checksumView(params));
        context.addHandler("startVideo", () => this.startVideo());
        context.addHandler("stopVideo", () => {
            this.stopVideo();
            return null;
        });
        // The virtual controller of GameController exists only on iPhones and iPads, while a page reads the gamepads of the browser.
        for (const method of ["showVirtualController", "hideVirtualController"]) {
            context.addHandler(method, () => {
                throw NativeDemoShared.failure("Only iPhones and iPads with iOS 17 or later connect the virtual controller of GameController.", "unsupported");
            });
        }

        context.addHandler("startTone", (params) => this.startTone(params));
        context.addHandler("stopTone", () => {
            this.stopTone();
            return null;
        });
        context.addHandler("burst", (params) => this.burst(params));
        context.addHandler("compute", async (params) => ({ primes: await NativeDemo.countPrimes(params.limit), thread: "main", detail: "slices on the main thread that yield to the page between them", language }));
        context.addHandler("fail", () => {
            throw NativeDemoShared.failure("The native demo failed on purpose.", "demoFailure", { reason: "requested", language });
        });
        context.addHandler("wait", (params, { signal }) => this.wait(params, signal));
        context.addHandler("parameters", () => context.parameters);
        context.addHandler("start", () => this.start());
        context.addHandler("ticks", (params) => this.setTicks(params));
        context.addHandler("showBanner", (params) => this.showBanner(params));
        context.addHandler("setBannerVisible", (params) => this.setBannerVisible(params));
        context.addHandler("removeBanner", () => {
            this.removeBanner();
            return null;
        });
        context.addHandler("showScreen", (params) => this.showModal(params));
        context.addHandler("pickFile", () => NativeDemo.pickFile());
        context.addHandler("notify", (params) => this.notify(params));
        // The plugin needs the Contact Picker API, which only browsers on phones offer, so the call shows how a requirement that the page lacks fails with the code `unsupported` and lists what is missing in `data.missing`. A browser that offers the API in a secure context gets the answer.
        context.addHandler("requirementCheck", () => {
            context.require({ secureContext: true, api: "navigator.contacts" });
            return { met: true, language };
        });
        // The plugin depends on the plugin `native-base`, whose module the page maps to `haylen-plugin:native-base`, so this module imports its class directly.
        context.addHandler("dependency", (params) => ({ text: NativeBase.describe(params.text), language }));
        context.addScreen("confirm", (params, screen) => NativeDemo.confirm(params, screen));
        // The redirect screen leaves this page for the confirm page, which comes back with the answer in the address, so the page loads again and the answer reaches the new app as `screenRestored`.
        context.addScreen("redirect", (params, screen) => screen.redirect(NativeDemo.screenPage("redirect", params, screen, { back: location.href })));
        this.simulations.addHandlers();

        if (context.restoredScreen) {
            NativeDemo.finishRedirect(context.restoredScreen);
        }

        window.addEventListener("hashchange", () => this.openUrl());
        this.openUrl();
        // The page goes on when an app stops, so the plugin ends what that app started.
        context.on("appStopping", () => this.stopWork());
        // The error screen of the app shows this error. The plugin keeps it and hands it to the next app when that app sends `start`.
        context.on("appErrorRaised", (fields) => {
            this.lastError = { message: fields.message, file: fields.file, line: fields.line, language };
        });
        context.emit("loaded", { language, platform: "web" }, { retain: true });
    }

    // The bytes of the app arrive as a `Uint8Array`, which the answer carries back as bytes.
    static echoBytes(params) {
        if (!(params.data instanceof Uint8Array)) {
            throw NativeDemoShared.failure('The method "echoBytes" needs bytes.', "invalidParams");
        }

        return { data: params.data, size: params.data.length, thread: "main", language: NativeDemoShared.kLanguage };
    }

    // The frame goes out in a data view on the heap of WebAssembly, which the app uploads into a texture in place, and the answer hands the reference of the page over to the engine.
    captureFrame(params) {
        const { width, height } = params;
        if (!NativeDemo.isImageSize(width, height)) {
            throw NativeDemoShared.failure('The method "captureFrame" needs a width and a height from 1 to 2048.', "invalidParams");
        }

        if (this.context.VarnDataView === null) {
            throw NativeDemoShared.failure("The memory of the engine stays in its worker in the Worker mode, so the web part of a plugin on the page makes no data view.", "unsupported");
        }

        this.frames += 1;
        const frame = this.context.VarnDataView.allocate(width * height * 4);
        NativeDemo.fillFrame(frame.bytes(), width, height, this.frames);
        return { frame, width, height, index: this.frames, language: NativeDemoShared.kLanguage };
    }

    // The view of the app arrives as a VarnDataView over the same memory, which the page reads and marks in place.
    checksumView(params) {
        if (!(params.view instanceof this.context.VarnDataView)) {
            throw NativeDemoShared.failure('The method "checksumView" needs a data view.', "invalidParams");
        }

        const bytes = params.view.bytes();
        let checksum = 0;
        for (const byte of bytes) {
            checksum = (checksum + byte) >>> 0;
        }

        const mark = new TextEncoder().encode("NATIVE");
        if (bytes.length >= mark.length) {
            bytes.set(mark);
        }

        return { checksum, size: bytes.length, mark: "NATIVE", language: NativeDemoShared.kLanguage };
    }

    // A canvas animates the picture 30 times per second, and the video stream hands each frame to the GPU as a `VideoFrame` of the canvas where the graphics API of the app samples it without reading its pixels, and copies its pixels elsewhere.
    startVideo() {
        const video = this.video;
        this.stopVideo();
        video.canvas = video.canvas || Object.assign(document.createElement("canvas"), { width: 320, height: 180 });
        video.timer = setInterval(() => {
            NativeDemoPicture.draw(video.canvas, video.frame++ / NativeDemoShared.kFramesPerSecond);
            video.stream.push(video.canvas);
        }, 1000 / NativeDemoShared.kFramesPerSecond);
        return { width: video.canvas.width, height: video.canvas.height, fps: NativeDemoShared.kFramesPerSecond, format: "RGBA", thread: "main", buffers: "videoFrame", language: NativeDemoShared.kLanguage };
    }

    // Synthesizes a sine wave a tenth of a second ahead of the clock of the page, which the audio stream copies into its ring.
    startTone(params) {
        this.stopTone();
        const frequency = params.frequency || 440;
        const synthesis = { started: performance.now(), phase: 0, written: 0, frequency };
        this.tone.timer = setInterval(() => this.synthesize(synthesis), 10);
        return { frequency, sampleRate: NativeDemo.kToneRate, channels: 1, format: "float32", language: NativeDemoShared.kLanguage };
    }

    synthesize(synthesis) {
        const rate = NativeDemo.kToneRate;
        const target = ((performance.now() - synthesis.started) / 1000 + 0.1) * rate;
        while (synthesis.written < target) {
            const samples = new Float32Array(rate / 100);
            for (let index = 0; index < samples.length; ++index) {
                samples[index] = Math.sin(synthesis.phase) * 0.3;
                synthesis.phase = (synthesis.phase + (2 * Math.PI * synthesis.frequency) / rate) % (2 * Math.PI);
            }

            this.tone.stream.push(samples);
            synthesis.written += samples.length;
        }
    }

    // Sends `count` batched events 30 times per second for `ticks` ticks, which reach the app as one list per frame, and then `burstDone`.
    burst(params) {
        this.stopBursts();
        const sent = { tick: 0 };
        this.bursts = setInterval(() => this.sendBurst(params, sent), 1000 / NativeDemoShared.kFramesPerSecond);
        return { count: params.count, ticks: params.ticks, language: NativeDemoShared.kLanguage };
    }

    sendBurst(params, sent) {
        const language = NativeDemoShared.kLanguage;
        for (let index = 0; index < params.count; ++index) {
            this.context.emit("burst", { tick: sent.tick, index, language }, { batched: true });
        }

        sent.tick += 1;
        if (sent.tick === params.ticks) {
            this.stopBursts();
            this.context.emit("burstDone", { events: params.count * params.ticks, ticks: params.ticks, language });
        }
    }

    // The call never answers by itself, so only a cancel or a timeout of the app aborts it, and the plugin tells the app that it heard it.
    wait(params, signal) {
        return new Promise((resolve, reject) => {
            signal.addEventListener("abort", () => {
                this.context.emit("waitCancelled", { token: params.token, language: NativeDemoShared.kLanguage });
                reject(NativeDemoShared.failure("The app gave the call up.", "cancelled"));
            });
        });
    }

    stopWork() {
        this.stopTicking();
        this.stopVideo();
        this.stopTone();
        this.stopBursts();
        this.simulations.stop();
        this.removeBanner();
    }

    // Every app that loads the Lua API sends `start`, and the plugin hands it the error that stopped the app before it in the page.
    start() {
        if (this.lastError) {
            this.context.emit("lastError", this.lastError, { retain: true });
            this.lastError = null;
        }

        return null;
    }

    setTicks(params) {
        const interval = params.interval;
        this.stopTicking();
        if (params.enabled) {
            this.ticks = 0;
            this.ticker = setInterval(() => {
                this.ticks += 1;
                this.context.emit("tick", { count: this.ticks, thread: "main", language: NativeDemoShared.kLanguage });
            }, interval * 1000);
        }

        return { enabled: params.enabled, interval };
    }

    showBanner(params) {
        if (params.anchor !== "top" && params.anchor !== "bottom") {
            throw NativeDemoShared.failure('The anchor of the banner is "top" or "bottom", not "' + params.anchor + '".', "invalidAnchor");
        }

        const placement = { anchor: params.anchor, reserve: params.reserve, width: 360, height: 56 };
        if (this.banner) {
            this.banner.update(placement);
        } else {
            this.bannerElement = NativeDemo.createBanner(this.context.parameters, () => this.bannerTapped());
            this.banner = this.context.overlay.add(this.bannerElement, placement);
        }

        this.bannerState = { anchor: params.anchor, reserve: params.reserve, visible: this.bannerElement.style.visibility !== "hidden" };
        return this.bannerState;
    }

    bannerTapped() {
        this.bannerTaps += 1;
        this.context.emit("bannerTapped", { count: this.bannerTaps, language: NativeDemoShared.kLanguage });
    }

    setBannerVisible(params) {
        if (!this.banner) {
            throw NativeDemoShared.failure('No banner shows. Call "showBanner" first.', "noBanner");
        }

        this.banner.setVisible(params.visible);
        this.bannerState = { ...this.bannerState, visible: params.visible };
        return this.bannerState;
    }

    removeBanner() {
        if (this.banner) {
            this.banner.remove();
            this.banner = null;
        }
    }

    // The modal screen covers the app while it shows, so the app stands still and stays silent until Close ends the cover.
    async showModal(params) {
        const color = NativeDemo.bannerColor(this.context.parameters);
        const started = performance.now();
        const cover = this.context.coverApp();
        try {
            await NativeDemo.showScreen(params.title || "Native screen", color);
        } finally {
            cover.release();
        }

        return { seconds: (performance.now() - started) / 1000 };
    }

    // The notification shows after the seconds pass while the page is open, since a page that closed runs no timers, and its click focuses the page and reaches the app as `notificationOpened`, retained like on the other platforms.
    async notify(params) {
        this.context.require({ secureContext: true, api: "Notification" });
        if (Notification.permission === "default") {
            await Notification.requestPermission();
        }

        if (Notification.permission !== "granted") {
            throw NativeDemoShared.failure("The person has not allowed the notifications of the page. The browser asks while the person has not decided, and after that the person allows them in the settings of the site.", "denied");
        }

        const identifier = `native-demo.${crypto.randomUUID()}`;
        setTimeout(() => this.showNotification(params, identifier), Math.max(params.seconds, 1) * 1000);
        return { identifier, seconds: params.seconds, language: NativeDemoShared.kLanguage };
    }

    showNotification(params, identifier) {
        const notification = new Notification(params.title, { body: params.body, tag: identifier });
        notification.addEventListener("click", () => {
            window.focus();
            notification.close();
            this.context.emit("notificationOpened", { identifier, title: params.title, action: "open", language: NativeDemoShared.kLanguage }, { retain: true });
        });
    }

    // The confirm screen opens in a popup inside the activation of the tap that asked for it, and answers with what the person picked there, which the popup posts back to this page.
    static async confirm(params, screen) {
        const answer = await screen.popup(NativeDemo.screenPage("popup", params, screen), { width: 440, height: 420 });
        screen.resolve({ confirmed: answer.confirmed, via: "popup", language: NativeDemoShared.kLanguage });
    }

    // The page stands in for links that open the app: the hash of its address when it loads and every later change of the hash, which the app hears as `linkOpened` and as the event of the plugin.
    openUrl() {
        if (location.hash.length > 1) {
            this.context.openLink(location.href);
            this.context.emit("urlOpened", { url: location.href }, { retain: true });
        }
    }
}

// The plugin class that the page starts with the context of the plugin.
export default class NativeDemoPlugin {
    start(context) {
        new NativeDemo(context).addHandlers();
        NativeDemoViews.add(context);
    }
}
