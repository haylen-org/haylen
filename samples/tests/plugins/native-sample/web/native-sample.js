// Native part of the plugin `native-sample` on the web: a greeting, a typed refusal, a handler that throws and a slow call that reports its cancellation.
export class NativeSample {
    static failure(message, code, data) {
        return Object.assign(new Error(message), { code, data });
    }

    static load(context) {
        context.register("greet", (params) => NativeSample.greet(params));
        context.register("refuse", () => {
            throw NativeSample.failure("JavaScript refused on purpose.", "refused", { reason: "requested" });
        });
        context.register("explode", () => {
            throw new TypeError("JavaScript threw on purpose.");
        });
        context.register("slow", (params, call) => NativeSample.slow(context, call));
    }

    static greet(params) {
        return new Promise((resolve) => setTimeout(() => resolve({ greeting: "Hello, " + params.name, language: "JavaScript" }), 50));
    }

    static slow(context, call) {
        return new Promise((resolve, reject) => {
            call.signal.addEventListener("abort", () => {
                context.emit("cancelled", { language: "JavaScript" });
                reject(call.signal.reason);
            });
        });
    }
}

export default function load(context) {
    return NativeSample.load(context);
}
