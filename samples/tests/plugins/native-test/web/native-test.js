// Stands in for the test library of the engine in the browser, which loads no native libraries: the page answers the functions of the library, its handlers and its events as methods and events of this plugin, and the Lua checks run against these answers.
export class NativeTest {
    // The report and the ready event come later, the way a thread of the library calls back.
    static kLaterMilliseconds = 10;

    static failure(message, code, data) {
        return Object.assign(new Error(message), { code, data });
    }

    static later(work) {
        setTimeout(work, NativeTest.kLaterMilliseconds);
    }

    static load(context) {
        context.register("add", (params) => params.a + params.b);
        context.register("scale", (params) => params.value * params.factor);
        context.register("origin", () => "javascript");
        context.register("pointAdd", (params) => ({ x: params.a.x + params.b.x, y: params.a.y + params.b.y }));
        context.register("rectGrow", (params) => NativeTest.rectGrow(params));
        context.register("fill", (params) => Array.from({ length: params.size }, (_, index) => (params.seed + index) % 256));
        context.register("checksum", (params) => params.bytes.reduce((hash, byte) => Math.imul(hash ^ byte, 16777619) >>> 0, 2166136261));
        context.register("reportLater", (params) => NativeTest.reportLater(context, params));
        context.register("init", () => NativeTest.init(context));
        context.register("echo", (params) => new Promise((resolve) => NativeTest.later(() => resolve({ echo: params, thread: true }))));
        context.register("fail", () => {
            throw NativeTest.failure("The native test failed on purpose.", "native_test_failure", { reason: "requested" });
        });
        context.register("wait", (params, call) => NativeTest.wait(context, call));
    }

    static rectGrow(params) {
        const { rect, amount } = params;
        return { origin: { x: rect.origin.x - amount, y: rect.origin.y - amount }, width: rect.width + amount * 2, height: rect.height + amount * 2 };
    }

    static reportLater(context, params) {
        NativeTest.later(() => context.emit("report", { value: params.value, data: [1, 2, 3, 4] }));
        return null;
    }

    static init(context) {
        NativeTest.later(() => context.emit("ready", { version: 1, origin: "javascript" }));
        return true;
    }

    static wait(context, call) {
        return new Promise((resolve, reject) => {
            call.signal.addEventListener("abort", () => {
                context.emit("cancelled", { call: call.call });
                reject(call.signal.reason);
            });
        });
    }
}

export default function load(context) {
    return NativeTest.load(context);
}
