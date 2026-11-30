// The page code of the app, which the page loads after `loader.js` and before the runtime starts, as `platforms.web.scripts` of `haylen.json` lists it.
// The platform bridge handlers of the app register here with `Module.haylen.register` in `Module.preRun`, and page code sends events to the app with `Module.haylen.emit` once the runtime started.
class AppPage {
    static greetings = 0;

    static start() {
        Module.preRun = Module.preRun ?? [];
        Module.preRun.push(() => Module.haylen.register("app.greet", (params) => AppPage.greet(params)));
    }

    // Answers `app.greet` with a greeting for the name that the app sends, and sends `app.greeted` with the count of greetings so far.
    static greet(params) {
        AppPage.greetings += 1;
        Module.haylen.emit("app.greeted", { count: AppPage.greetings });
        return { message: `Hello, ${params.name}, from JavaScript.` };
    }
}

AppPage.start();
