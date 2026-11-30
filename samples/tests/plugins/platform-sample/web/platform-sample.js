// Native part of the plugin `platform-sample` on the web, in JavaScript. It answers `platform-sample.echo` and `platform-sample.ticker`, and sends `platform-sample.activity` when the tab shows or hides.
export class PlatformSample {
    static load(context) {
        context.register("echo", (params) => PlatformSample.echo(params));
        context.register("ticker", (params) => PlatformSample.ticker(context, params));
        document.addEventListener("visibilitychange", () => context.emit("activity", { state: document.visibilityState, source: "JavaScript" }));
    }

    static echo(params) {
        const text = typeof params.text === "string" ? params.text : "";
        if (!text) {
            throw new Error('The method "platform-sample.echo" needs a text.');
        }

        return { echo: text, characters: [...text].length, language: "JavaScript", system: navigator.userAgent };
    }

    static ticker(context, params) {
        const count = Number.isInteger(params.count) && params.count > 0 ? params.count : 5;
        const interval = Number.isFinite(params.interval) && params.interval > 0 ? params.interval : 500;
        const ticks = { sent: 0, timer: null };
        ticks.timer = setInterval(() => PlatformSample.tick(context, ticks, count), interval);
        return { started: true, count, interval };
    }

    static tick(context, ticks, count) {
        ticks.sent += 1;
        context.emit("tick", { count: ticks.sent, total: count, source: "JavaScript" });
        if (ticks.sent === count) {
            clearInterval(ticks.timer);
        }
    }
}

export default function load(context) {
    return PlatformSample.load(context);
}
