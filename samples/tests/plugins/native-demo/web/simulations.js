// The simulations of SDKs on the web, built on the APIs of the browser alone: the camera of `getUserMedia` into the video stream `camera` with photos as JPEG bytes, the microphone into the audio stream `microphone` with its level, the Geolocation API, a drawn map over the canvas, the Web Share API, other apps through their links, and a fake store, fake ads and a fake sign-in whose dialogs are screens of the plugin. A browser without an API, or a page outside a secure context, fails the call with the code `unsupported` and the list of what is missing.
import { NativeDemoShared } from "./demo-shared.js";

// The local storage of the page keeps the purchases and the account, and a page without it, such as one with blocked storage, keeps them while it lives.
export class NativeDemoSaved {
    static memory = new Map();

    static get(key) {
        try {
            return JSON.parse(localStorage.getItem(key));
        } catch (error) {
            console.info("The local storage of the page could not read the demo data, so the page keeps it in memory: " + error.message);
            return NativeDemoSaved.memory.has(key) ? NativeDemoSaved.memory.get(key) : null;
        }
    }

    static set(key, value) {
        NativeDemoSaved.memory.set(key, value);
        try {
            if (value === null) {
                localStorage.removeItem(key);
            } else {
                localStorage.setItem(key, JSON.stringify(value));
            }
        } catch (error) {
            console.info("The local storage of the page could not keep the demo data, so the page keeps it in memory: " + error.message);
        }
    }
}

export class NativeDemoSimulations {
    // The facing modes of Media Capture for the facings of the plugin, the camera toward the person and the one away from them.
    static kFacingModes = { front: "user", back: "environment" };
    static kProducts = [
        { id: "coins.small", title: "A pouch of coins", description: "100 coins for the shop of the app.", price: "0.99", currency: "USD", kind: "consumable" },
        { id: "coins.large", title: "A chest of coins", description: "1200 coins for the shop of the app.", price: "9.99", currency: "USD", kind: "consumable" },
        { id: "ads.remove", title: "No more ads", description: "Removes the ads of the demo for good.", price: "2.99", currency: "USD", kind: "nonConsumable" },
    ];
    static kAccounts = [
        { userId: "demo-ana", name: "Ana Souza", email: "ana@example.com" },
        { userId: "demo-bruno", name: "Bruno Lima", email: "bruno@example.com" },
    ];
    static kPurchasesKey = "native-demo.purchases";
    static kAccountKey = "native-demo.account";
    static kMicrophoneProcessor = "registerProcessor('native-demo-microphone', class extends AudioWorkletProcessor { process(inputs) { if (inputs[0][0]) { this.port.postMessage(inputs[0][0].slice()); } return true; } });";
    static kLinks = { maps: "geo:-22.9519,-43.2105", mail: "mailto:demo@example.com?subject=Native%20Demo" };

    constructor(context) {
        this.context = context;
        this.camera = { stream: context.openVideoStream("camera"), media: null, video: null, timer: null };
        this.microphone = { stream: null, media: null, audio: null, squares: 0, measured: 0 };
        this.map = null;
    }

    // Transactions and tokens need only to differ from each other, so they come from the clock and a random number, which pages outside a secure context have too.
    static newId() {
        return Date.now().toString(36) + "-" + Math.random().toString(36).slice(2, 10);
    }

    // The browser asks the person for the camera or the microphone when the page opens it, so a refusal fails the call with the code `denied` and a device without it with the code `unsupported`.
    static async openMedia(constraints, capability, absent, failed) {
        try {
            return await navigator.mediaDevices.getUserMedia(constraints);
        } catch (error) {
            if (error.name === "NotAllowedError") {
                throw NativeDemoShared.failure(`The person has not allowed ${capability}. The browser asks again when the page opens it, unless the person blocked it in the settings of the site.`, "denied");
            }

            if (error.name === "NotFoundError" || error.name === "OverconstrainedError") {
                throw NativeDemoShared.failure(absent, "unsupported");
            }

            throw NativeDemoShared.failure(failed.message + error.message, failed.code);
        }
    }

    // The person may answer the browser after the app gave the call up, such as by stopping, and nothing hears the camera or the microphone then.
    static endGivenUp(signal, media) {
        if (signal.aborted) {
            media.getTracks().forEach((track) => track.stop());
            throw NativeDemoShared.failure("The app gave the call up.", "cancelled");
        }
    }

    // A dialog over the canvas with a title, a message and a button for each choice, the way the sheets of SDKs ask. It resolves with the index of the choice, or `null` for the choice that cancels and for Escape, and the screen that the app gives up closes it.
    static ask(screen, title, message, choices, cancel) {
        return new Promise((resolve) => {
            const dialog = document.createElement("dialog");
            dialog.style.cssText = "max-width:420px;border:0;border-radius:14px;padding:24px;font:16px system-ui,sans-serif;color:#1b1e2b;background:#fff;box-shadow:0 12px 40px rgba(0,0,0,0.4);";
            const heading = document.createElement("h2");
            heading.textContent = title;
            heading.style.cssText = "margin:0 0 8px;font:700 20px system-ui,sans-serif;";
            const text = document.createElement("p");
            text.textContent = message;
            text.style.margin = "0 0 20px";
            const buttons = document.createElement("div");
            buttons.style.cssText = "display:flex;flex-direction:column;gap:8px;";
            const picked = { answer: null };
            const first = choices.map((choice, index) => NativeDemoSimulations.addChoice(buttons, dialog, picked, choice, index, true))[0];
            NativeDemoSimulations.addChoice(buttons, dialog, picked, cancel, null, false);
            dialog.append(heading, text, buttons);
            dialog.addEventListener("close", () => {
                dialog.remove();
                resolve(picked.answer);
            });
            screen.signal.addEventListener("abort", () => dialog.close());
            document.body.append(dialog);
            dialog.showModal();
            first.focus();
        });
    }

    static addChoice(buttons, dialog, picked, label, index, primary) {
        const button = document.createElement("button");
        button.textContent = label;
        button.style.cssText = "font:600 15px system-ui,sans-serif;padding:10px 16px;border:0;border-radius:8px;cursor:pointer;" + (primary ? "background:#4c7dff;color:#fff;" : "background:#e6e8ef;color:#1b1e2b;");
        button.addEventListener("click", () => {
            picked.answer = index;
            dialog.close();
        });
        buttons.append(button);
        return button;
    }

    // The map view of the demo, which draws what a view of a map SDK shows without the SDK or the network: the sea, a coast, a grid, roads and a pin on the place with its coordinates.
    static drawMap(latitude, longitude) {
        const scale = window.devicePixelRatio || 1;
        const canvas = document.createElement("canvas");
        canvas.width = 360 * scale;
        canvas.height = 220 * scale;
        canvas.style.cssText = "width:360px;height:220px;border-radius:12px;";
        const context = canvas.getContext("2d");
        context.scale(scale, scale);
        NativeDemoSimulations.drawLand(context, latitude);
        NativeDemoSimulations.drawRoads(context);
        NativeDemoSimulations.drawPin(context, latitude, longitude);
        return canvas;
    }

    static drawLand(context, latitude) {
        context.fillStyle = "#aad3df";
        context.fillRect(0, 0, 360, 220);
        const wave = (latitude - Math.floor(latitude)) * 55;
        context.fillStyle = "#e8e1ca";
        context.beginPath();
        context.moveTo(0, 77 + wave);
        context.bezierCurveTo(108, 33, 216, 132 - wave, 360, 66);
        context.lineTo(360, 220);
        context.lineTo(0, 220);
        context.fill();
        context.strokeStyle = "rgba(0,0,0,0.24)";
        context.lineWidth = 1;
        for (let step = 1; step < 6; ++step) {
            context.beginPath();
            context.moveTo((360 * step) / 6, 0);
            context.lineTo((360 * step) / 6, 220);
            context.moveTo(0, (220 * step) / 6);
            context.lineTo(360, (220 * step) / 6);
            context.stroke();
        }
    }

    static drawRoads(context) {
        context.strokeStyle = "#fff";
        context.lineWidth = 4;
        context.beginPath();
        context.moveTo(0, 165);
        context.lineTo(360, 121);
        context.moveTo(216, 220);
        context.lineTo(162, 88);
        context.stroke();
    }

    static drawPin(context, latitude, longitude) {
        context.fillStyle = "#db4437";
        context.beginPath();
        context.arc(180, 100, 9, 0, Math.PI * 2);
        context.fill();
        context.beginPath();
        context.moveTo(172, 104);
        context.lineTo(188, 104);
        context.lineTo(180, 118);
        context.fill();
        context.fillStyle = "#fff";
        context.beginPath();
        context.arc(180, 100, 3.5, 0, Math.PI * 2);
        context.fill();
        context.fillStyle = "#202124";
        context.font = "12px system-ui,sans-serif";
        context.fillText(latitude.toFixed(4) + ", " + longitude.toFixed(4), 10, 210);
    }

    stopCamera() {
        const camera = this.camera;
        clearInterval(camera.timer);
        camera.timer = null;
        camera.media?.getTracks().forEach((track) => track.stop());
        camera.media = null;
    }

    stopMicrophone() {
        const microphone = this.microphone;
        microphone.media?.getTracks().forEach((track) => track.stop());
        microphone.media = null;
        microphone.audio?.close();
        microphone.audio = null;
    }

    removeMap() {
        this.map?.remove();
        this.map = null;
    }

    // Ends what the app that stops left running.
    stop() {
        this.stopCamera();
        this.stopMicrophone();
        this.removeMap();
    }

    addHandlers() {
        const context = this.context;
        const language = NativeDemoShared.kLanguage;
        context.addHandler("startCamera", (params, { signal }) => this.startCamera(params, signal));
        context.addHandler("stopCamera", () => {
            this.stopCamera();
            return null;
        });
        context.addHandler("takePhoto", () => this.takePhoto());
        context.addHandler("startMicrophone", (params, { signal }) => this.startMicrophone(signal));
        context.addHandler("stopMicrophone", () => {
            this.stopMicrophone();
            return null;
        });
        context.addHandler("location", () => this.locate());
        context.addHandler("showMap", (params) => this.showMap(params));
        context.addHandler("removeMap", () => {
            this.removeMap();
            return null;
        });
        context.addHandler("share", (params) => this.share(params));
        context.addHandler("openApp", (params) => NativeDemoSimulations.openApp(params));
        context.addHandler("products", () => NativeDemoSimulations.kProducts);
        context.addHandler("restorePurchases", () => this.restorePurchases());
        context.addHandler("currentUser", () => NativeDemoSaved.get(NativeDemoSimulations.kAccountKey));
        context.addHandler("signOut", () => {
            NativeDemoSaved.set(NativeDemoSimulations.kAccountKey, null);
            context.emit("userChanged", null);
            return null;
        });
        context.addScreen("purchase", (params, screen) => this.purchase(params, screen));
        context.addScreen("interstitial", async (params, screen) => {
            await NativeDemoSimulations.ask(screen, "Demo ad", "A fake full-screen ad of the demo plugin, which covers the app until it closes.", ["Continue to the app"], "Close");
            screen.resolve({ closed: true, language });
        });
        context.addScreen("rewarded", (params, screen) => this.rewarded(screen));
        context.addScreen("signIn", (params, screen) => this.signIn(screen));
    }

    // The camera plays in a video element of its own, which a timer copies into the stream 30 times per second. A facing asks the browser for exactly that camera, so a device without one fails instead of showing another camera, and the answer tells the facing that the browser reports for the camera that opened.
    async startCamera(params, signal) {
        this.context.require({ secureContext: true, api: "navigator.mediaDevices.getUserMedia", permissionsPolicy: "camera" });
        this.stopCamera();
        const camera = this.camera;
        const facingModes = NativeDemoSimulations.kFacingModes;
        const video = { width: 640, height: 480 };
        let absent = "This device has no camera.";
        if (params.facing) {
            video.facingMode = { exact: facingModes[params.facing] };
            absent = `This device has no camera that faces ${params.facing}.`;
        }

        const media = await NativeDemoSimulations.openMedia({ video }, "the camera", absent, { message: "The camera did not start: ", code: "cameraFailed" });
        NativeDemoSimulations.endGivenUp(signal, media);
        camera.media = media;
        camera.video = Object.assign(document.createElement("video"), { muted: true, playsInline: true, srcObject: camera.media });
        await camera.video.play();
        NativeDemoSimulations.endGivenUp(signal, media);
        camera.timer = setInterval(() => camera.stream.push(camera.video), 1000 / NativeDemoShared.kFramesPerSecond);
        const reported = camera.media.getVideoTracks()[0].getSettings().facingMode;
        const facing = Object.keys(facingModes).find((name) => facingModes[name] === reported) || "unspecified";
        return { width: camera.video.videoWidth, height: camera.video.videoHeight, facing, language: NativeDemoShared.kLanguage };
    }

    async takePhoto() {
        const camera = this.camera;
        if (!camera.timer) {
            throw NativeDemoShared.failure('The camera is off. Call "startCamera" first.', "cameraOff");
        }

        const canvas = Object.assign(document.createElement("canvas"), { width: camera.video.videoWidth, height: camera.video.videoHeight });
        canvas.getContext("2d").drawImage(camera.video, 0, 0);
        const blob = await new Promise((resolve) => canvas.toBlob(resolve, "image/jpeg", 0.8));
        return { jpeg: new Uint8Array(await blob.arrayBuffer()), width: canvas.width, height: canvas.height, language: NativeDemoShared.kLanguage };
    }

    // The microphone plays into an audio worklet whose processor posts every block of samples to the page, which pushes them into the stream and measures their level about ten times per second.
    async startMicrophone(signal) {
        this.context.require({ secureContext: true, api: ["navigator.mediaDevices.getUserMedia", "AudioWorkletNode"], permissionsPolicy: "microphone" });
        this.stopMicrophone();
        const microphone = this.microphone;
        const media = await NativeDemoSimulations.openMedia({ audio: true }, "the microphone", "This device has no microphone.", { message: "The microphone did not start: ", code: "microphoneFailed" });
        NativeDemoSimulations.endGivenUp(signal, media);
        microphone.media = media;
        microphone.audio = new AudioContext();
        const sampleRate = microphone.audio.sampleRate;
        microphone.stream = this.context.openAudioStream("microphone", { sampleRate, channels: 1 });
        await microphone.audio.audioWorklet.addModule(URL.createObjectURL(new Blob([NativeDemoSimulations.kMicrophoneProcessor], { type: "text/javascript" })));
        NativeDemoSimulations.endGivenUp(signal, media);
        const node = new AudioWorkletNode(microphone.audio, "native-demo-microphone");
        microphone.squares = 0;
        microphone.measured = 0;
        node.port.onmessage = ({ data }) => this.heard(data, sampleRate);
        microphone.audio.createMediaStreamSource(microphone.media).connect(node);
        return { sampleRate, channels: 1, language: NativeDemoShared.kLanguage };
    }

    heard(samples, sampleRate) {
        const microphone = this.microphone;
        microphone.stream.push(samples);
        for (const sample of samples) {
            microphone.squares += sample * sample;
        }

        microphone.measured += samples.length;
        if (microphone.measured >= sampleRate / 10) {
            this.context.emit("microphoneLevel", { level: Math.sqrt(microphone.squares / microphone.measured), language: NativeDemoShared.kLanguage });
            microphone.squares = 0;
            microphone.measured = 0;
        }
    }

    // The browser asks the person for the location when the page reads it, so a refusal fails the call with the code `denied`.
    async locate() {
        this.context.require({ secureContext: true, api: "navigator.geolocation", permissionsPolicy: "geolocation" });
        return new Promise((resolve, reject) => {
            navigator.geolocation.getCurrentPosition(
                (position) => resolve({ latitude: position.coords.latitude, longitude: position.coords.longitude, accuracy: position.coords.accuracy, language: NativeDemoShared.kLanguage }),
                (error) => reject(NativeDemoSimulations.locationFailure(error)),
                { timeout: 15000 },
            );
        });
    }

    static locationFailure(error) {
        if (error.code === error.PERMISSION_DENIED) {
            return NativeDemoShared.failure("The person has not allowed the location. The browser asks again when the page reads it, unless the person blocked it in the settings of the site.", "denied");
        }

        return NativeDemoShared.failure("The location is unknown: " + error.message, "locationUnknown");
    }

    showMap(params) {
        if (params.anchor !== "top" && params.anchor !== "bottom") {
            throw NativeDemoShared.failure('The anchor of the map is "top" or "bottom", not "' + params.anchor + '".', "invalidAnchor");
        }

        this.removeMap();
        this.map = this.context.overlay.add(NativeDemoSimulations.drawMap(params.latitude, params.longitude), { anchor: params.anchor, width: 360, height: 220, margin: 16 });
        return { anchor: params.anchor, latitude: params.latitude, longitude: params.longitude, drawnWith: "a canvas of the page", language: NativeDemoShared.kLanguage };
    }

    // The share sheet of the browser opens only right after a click, a tap or a key press, and tells whether the person shared.
    async share(params) {
        this.context.require({ secureContext: true, api: "navigator.share" });
        try {
            await navigator.share(params.url ? { text: params.text, url: params.url } : { text: params.text });
            return { shared: true, language: NativeDemoShared.kLanguage };
        } catch (error) {
            if (error.name === "AbortError") {
                return { shared: false, language: NativeDemoShared.kLanguage };
            }

            throw NativeDemoShared.failure("The share sheet did not open: " + error.message, error.name === "NotAllowedError" ? "noUserGesture" : "unsupported");
        }
    }

    // A page reaches the maps and the mail of the system through their links, and has no link to the settings of the browser.
    static openApp(params) {
        if (params.kind === "settings") {
            throw NativeDemoShared.failure("A web page cannot open the settings of the browser or of the system.", "unsupported", { language: NativeDemoShared.kLanguage });
        }

        const href = NativeDemoSimulations.kLinks[params.kind];
        if (!href) {
            throw NativeDemoShared.failure('The app to open is "settings", "maps" or "mail", not "' + params.kind + '".', "invalidApp");
        }

        const link = Object.assign(document.createElement("a"), { href, target: "_blank", rel: "noopener" });
        link.click();
        return { opened: true, language: NativeDemoShared.kLanguage };
    }

    restorePurchases() {
        const kept = NativeDemoSaved.get(NativeDemoSimulations.kPurchasesKey) || [];
        for (const purchase of kept) {
            this.context.emit("purchaseUpdated", { ...purchase, state: "restored", language: NativeDemoShared.kLanguage });
        }

        return kept;
    }

    async purchase(params, screen) {
        const language = NativeDemoShared.kLanguage;
        const product = NativeDemoSimulations.kProducts.find((item) => item.id === params.productId);
        if (!product) {
            throw NativeDemoShared.failure('The store has no product "' + params.productId + '".', "unknownProduct");
        }

        const picked = await NativeDemoSimulations.ask(screen, product.title, product.description + " This purchase is a simulation, and nothing is charged.", ["Buy for " + product.price + " " + product.currency], "Cancel");
        if (picked === null) {
            throw NativeDemoShared.failure("The person cancelled the purchase.", "cancelled");
        }

        const purchase = { productId: product.id, transactionId: NativeDemoSimulations.newId() };
        if (product.kind === "nonConsumable") {
            const key = NativeDemoSimulations.kPurchasesKey;
            NativeDemoSaved.set(key, [...(NativeDemoSaved.get(key) || []).filter((kept) => kept.productId !== product.id), purchase]);
        }

        this.context.emit("purchaseUpdated", { ...purchase, state: "purchased", language });
        screen.resolve({ ...purchase, receipt: btoa(JSON.stringify(purchase)), language });
    }

    async rewarded(screen) {
        const language = NativeDemoShared.kLanguage;
        const rewarded = (await NativeDemoSimulations.ask(screen, "Demo rewarded ad", "Watch this fake ad to the end to earn 50 coins.", ["Watch to the end"], "Skip")) !== null;
        if (rewarded) {
            this.context.emit("adRewarded", { amount: 50, currency: "coins", language });
        }

        screen.resolve({ rewarded, amount: rewarded ? 50 : 0, currency: "coins", language });
    }

    async signIn(screen) {
        const accounts = NativeDemoSimulations.kAccounts;
        const picked = await NativeDemoSimulations.ask(screen, "Sign in to the demo", "Pick a fake account. No password and no network take part.", accounts.map((account) => account.name + ", " + account.email), "Cancel");
        if (picked === null) {
            throw NativeDemoShared.failure("The person cancelled the sign-in.", "cancelled");
        }

        const account = { ...accounts[picked], token: NativeDemoSimulations.newId(), language: NativeDemoShared.kLanguage };
        NativeDemoSaved.set(NativeDemoSimulations.kAccountKey, account);
        this.context.emit("userChanged", account);
        screen.resolve(account);
    }
}
