// The splash of a Haylen page and its turn screen, which the default shell of `haylen_add_app` and the loader of the web backend share with the style of `haylen-splash.css`. It follows the elements of the page by their ids: `#splash` with `#splash-logo`, which a page may leave out to show the bar alone, `#splash-progress` with `#splash-bar`, `#splash-percent`, `#splash-status` and `#splash-details`, and `#turn` with `#turn-caption`, which a page may leave out to show the app as the browser holds it.
class HaylenSplash {
    constructor(page) {
        this.splash = page.getElementById("splash");
        this.logo = page.getElementById("splash-logo");
        this.bar = page.getElementById("splash-bar");
        this.track = page.getElementById("splash-progress");
        this.percent = page.getElementById("splash-percent");
        this.status = page.getElementById("splash-status");
        this.details = page.getElementById("splash-details");
        this.turnScreen = page.getElementById("turn");
        this.turnCaption = page.getElementById("turn-caption");
        this.started = false;
    }

    // Shows the content of a splash that waited with the class `starting` for its logo.
    show() {
        this.splash.classList.remove("starting");
    }

    // Shows how much of the start downloaded, as `{loaded, total}` in bytes, with a total of 0 while a size is unknown, which turns the bar into a sweep without a percentage.
    progress({ loaded, total }) {
        const percent = total > 0 ? Math.min(100, Math.round((loaded * 100) / total)) : null;
        this.track.classList.toggle("indeterminate", percent === null);
        this.bar.style.width = percent === null ? "" : percent + "%";
        this.percent.textContent = percent === null ? "" : percent + "%";
        if (percent === null) {
            this.track.removeAttribute("aria-valuenow");
        } else {
            this.track.setAttribute("aria-valuenow", String(percent));
        }
    }

    // Replaces the bar with the failure of a start that never reached the app, and with its details where the page has room for them.
    fail(message, detail) {
        this.splash.classList.remove("starting", "hidden");
        this.splash.classList.add("failed");
        this.status.textContent = message;
        this.status.hidden = false;
        if (detail && this.details !== null) {
            this.details.textContent = detail;
            this.details.hidden = false;
        }
    }

    // Fades the splash out over the seconds of the fade out of `haylen.json`.
    hide(fadeOut) {
        this.splash.style.transitionDuration = fadeOut + "s";
        this.splash.classList.add("hidden");
    }

    // Covers the page with the turn screen while a phone or a tablet holds it in an orientation that the app does not take.
    turn({ turn, orientation }) {
        if (this.turnScreen === null) {
            return;
        }

        this.turnCaption.textContent = "Turn your device to " + orientation + ".";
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

    // Follows the runtime through the callbacks of `Module.haylen`: its downloads, the end of the splash, the turn screen and the errors that keep the app from starting, which replace the bar, while the runtime shows the errors of an app that runs on its error screen.
    follow(haylen) {
        haylen.onLoadProgress = (progress) => this.progress(progress);
        haylen.onStarted = () => {
            this.started = true;
        };
        haylen.onSplashEnded = ({ fadeOut }) => this.hide(fadeOut);
        haylen.onTurnDevice = (screen) => this.turn(screen);
        haylen.onError = (error) => this.failStart(error);
    }

    failStart(error) {
        const traceback = error.traceback ? "\n\n" + error.traceback : "";
        console.error(error.message + traceback);

        if (!this.started) {
            this.fail("The app could not start.", error.message + traceback);
        }
    }
}
