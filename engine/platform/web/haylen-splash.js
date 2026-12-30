// The splash of a Haylen page and its turn screen, which the default shell of `haylen_add_app` and the loader of the web backend share with the style of `haylen-splash.css`. It follows the elements of the page by their ids: `#splash` with `#splash-logo`, which a page may leave out to show the bar alone, `#splash-progress` with `#splash-bar`, `#splash-percent`, `#splash-status`, `#splash-details` and the button `#splash-retry`, which loads the page again after a failure and which a page may leave out, and `#turn` with the empty `<svg>` of `#turn-icon`, which it draws, and `#turn-caption`, which a page may leave out to show the app as the browser holds it, and the button `#turn-play`, which plays without turning the device and which a page may leave out.
class HaylenSplash {
    // The symbol of the turn screen, which the turn screens of Android and Apple platforms draw with the same lines: a phone held upright with a home indicator at its bottom, between two arrows that turn it clockwise. The style of `#turn-icon` turns it a quarter for an app of landscape.
    static kTurnIcon =
        '<g fill="none" stroke="currentColor" stroke-width="4" stroke-linecap="round" stroke-linejoin="round">' +
        '<rect x="32" y="22" width="32" height="52" rx="6"/>' +
        '<path d="M43 66.5H53" stroke-width="3"/>' +
        '<path d="M28 13.36A40 40 0 0 1 85.59 34.32M77.43 30.51L85.59 34.32L89.4 26.17"/>' +
        '<path d="M68 82.64A40 40 0 0 1 10.41 61.68M18.57 65.49L10.41 61.68L6.6 69.83"/>' +
        "</g>";

    constructor(page) {
        this.splash = page.getElementById("splash");
        this.logo = page.getElementById("splash-logo");
        this.bar = page.getElementById("splash-bar");
        this.track = page.getElementById("splash-progress");
        this.percent = page.getElementById("splash-percent");
        this.status = page.getElementById("splash-status");
        this.details = page.getElementById("splash-details");
        this.retry = page.getElementById("splash-retry");
        this.turnScreen = page.getElementById("turn");
        this.turnIcon = page.getElementById("turn-icon");
        this.turnCaption = page.getElementById("turn-caption");
        page.getElementById("turn-play")?.addEventListener("click", () => this.haylen.playAnyway());
        this.started = false;
        this.reached = null;
        this.retry?.addEventListener("click", () => location.reload());
        if (this.turnIcon !== null) {
            this.turnIcon.innerHTML = HaylenSplash.kTurnIcon;
        }

        HaylenSplash.holdGestures(page);
    }

    // The page belongs to the app, as the style of `haylen-splash.css` says. Safari zooms on a pinch whatever the `touch-action` of the page, and a browser drags images and opens its menu on a long press or a right click, so the page cancels them, except the menu over a field and over the details of a failure, whose text the person copies.
    static holdGestures(page) {
        for (const type of ["gesturestart", "gesturechange", "gestureend"]) {
            page.addEventListener(type, (event) => event.preventDefault(), { passive: false });
        }

        page.addEventListener("dragstart", (event) => event.preventDefault());
        page.addEventListener("contextmenu", (event) => HaylenSplash.holdMenu(event));
    }

    static holdMenu(event) {
        const target = event.target instanceof Element ? event.target : null;
        if (target === null || target.closest("input, textarea, [contenteditable], #splash-details") === null) {
            event.preventDefault();
        }
    }

    // Shows the content of a splash that waited with the class `starting` for its logo.
    show() {
        this.splash.classList.remove("starting");
    }

    // Shows how much of the start downloaded, as `{loaded, total}` in bytes, with a total of 0 while a size is unknown, which turns the bar into a sweep without a percentage. A file whose connection dropped starts over, and the runtime may ask for more files once the first ones arrived, so the bar stays at the furthest place it reached until the start passes it.
    progress({ loaded, total }) {
        const percent = total > 0 ? Math.min(100, Math.round((loaded * 100) / total)) : null;
        if (this.reached !== null && (percent === null || percent <= this.reached)) {
            return;
        }

        this.reached = percent;
        this.track.classList.toggle("indeterminate", percent === null);
        this.bar.style.width = percent === null ? "" : percent + "%";
        this.percent.textContent = percent === null ? "" : percent + "%";
        if (percent === null) {
            this.track.removeAttribute("aria-valuenow");
        } else {
            this.track.setAttribute("aria-valuenow", String(percent));
        }
    }

    // Shows a line under the bar while the start goes on, such as one about a slow connection, or takes it away with an empty text. A splash that still waited for its logo shows its content with it.
    tell(message) {
        this.show();
        this.status.textContent = message;
        this.status.hidden = message === "";
    }

    // Replaces the bar with the failure of a start that never reached the app, with its details where the page has room for them, and with the button that loads the page again, which takes the files that the browser kept from its cache. The failure reaches the console too, so the log of the page tells why the app never started.
    fail(message, detail) {
        console.error(detail ? message + "\n\n" + detail : message);
        this.splash.classList.remove("starting", "hidden");
        this.splash.classList.add("failed");
        this.status.textContent = message;
        this.status.hidden = false;
        if (detail && this.details !== null) {
            this.details.textContent = detail;
            this.details.hidden = false;
        }
        if (this.retry !== null) {
            this.retry.hidden = false;
        }
    }

    // Fades the splash out over the seconds of the fade out of `haylen.json`, with a bar that tells that the start is over, also when the browser already held a part of it.
    hide(fadeOut) {
        this.progress({ loaded: 1, total: 1 });
        this.splash.style.transitionDuration = fadeOut + "s";
        this.splash.classList.add("hidden");
    }

    // Covers the page with the turn screen while a phone or a tablet holds it in an orientation that the app does not take.
    turn({ turn, orientation }) {
        if (this.turnScreen === null) {
            return;
        }

        this.turnCaption.textContent = "Turn your device to " + orientation + ".";
        if (this.turnIcon !== null) {
            this.turnIcon.classList.toggle("landscape", orientation === "landscape");
        }
        this.turnScreen.hidden = !turn;
    }

    // The colors of a page are `rgba(r, g, b, a)`, and the splash shows dark content over a background whose relative luminance passes one half.
    static isLight(color) {
        const [red, green, blue] = color.match(/\d+/g).map(Number);
        return (0.2126 * red + 0.7152 * green + 0.0722 * blue) / 255 > 0.5;
    }

    // Takes the background of the splash and of the turn screen. A transparent app lets the page behind its canvas show through, so only the splash and the turn screen keep the background.
    setBackground(color, transparent) {
        const root = document.documentElement;
        root.style.setProperty("--splash-background", color);
        if (transparent) {
            root.style.background = "transparent";
            document.body.style.background = "transparent";
        }

        const light = HaylenSplash.isLight(color);
        this.splash.classList.toggle("light", light);
        if (this.turnScreen !== null) {
            this.turnScreen.classList.toggle("light", light);
        }
    }

    // Follows the runtime through the callbacks of `Module.haylen`: its downloads, which go on from what the page itself downloaded in `before`, the end of the splash, the turn screen and the errors that keep the app from starting, which replace the bar, while the runtime shows the errors of an app that runs on its error screen, but for the loss of its graphics. The runtime script that does not load or that the browser cannot run tells no callback, so the splash hears it from the page, by the absolute address of the script on a page that holds scripts of others too.
    follow(haylen, script = null, before = { loaded: 0, total: 0 }) {
        this.haylen = haylen;
        window.addEventListener("error", (event) => this.hearScript(event, script), true);
        haylen.onLoadProgress = ({ loaded, total }) => this.progress({ loaded: before.loaded + loaded, total: total > 0 ? before.total + total : 0 });
        haylen.onStarted = () => {
            this.started = true;
        };
        haylen.onSplashEnded = ({ fadeOut }) => this.hide(fadeOut);
        haylen.onTurnDevice = (screen) => this.turn(screen);
        haylen.onError = (error) => this.failStart(error);
    }

    // A script whose element has a listener of its own for a failed download, such as one that the page asks for again, is none of the splash. An error event without an error, such as the one of a layout that settles late, belongs to no script that failed. The runtime tells its own failures through `onError` once its script ran.
    hearScript(event, script) {
        const unloaded = event.target instanceof HTMLScriptElement;
        const address = unloaded ? event.target.src : event.filename;
        if (this.started || (unloaded && event.target.onerror !== null) || this.haylen.editor !== undefined || (script !== null && address !== script) || (!unloaded && !event.error)) {
            return;
        }

        const name = new URL(address, document.baseURI).pathname.split("/").pop();
        if (unloaded) {
            this.failStart(new Error("The script \"" + name + "\" could not be loaded. Check your connection to the internet and try again."));
        } else if (event.error instanceof SyntaxError) {
            this.failStart(new Error("The browser could not read the script \"" + name + "\": " + event.error.message + ". Update the browser, or upload every file of the site again."));
        } else {
            this.failStart(new Error(event.error.message ?? String(event.error)));
        }
    }

    // The engine shows the errors of an app that runs on its error screen, while an app that lost its graphics for good has no screen left, so the splash comes back for it.
    failStart(error) {
        const traceback = error.traceback ? "\n\n" + error.traceback : "";
        if (error.phase === "graphics") {
            this.fail("The graphics of this page stopped and did not start again. Try again, or start the browser again if that does not help.", error.message);
            return;
        }

        if (this.started) {
            console.error(error.message + traceback);
            return;
        }

        this.fail("The app could not start.", error.message + traceback);
    }
}
