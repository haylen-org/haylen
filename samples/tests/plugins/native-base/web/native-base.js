// Native part of the plugin `native-base` on the web. Its helper `describe` is a method of the exported class, which the web modules of the plugins that depend on it import from `haylen-plugin:native-base`, so they share this one instance of the module, and its method answers the app with the same text.
export class NativeBase {
    static describe(text) {
        return `${text}, as the native part of native-base wrote it on the web.`;
    }

    static load(context) {
        context.register("describe", (params) => ({ text: NativeBase.describe(params.text), language: "JavaScript" }));
    }
}

export default function load(context) {
    return NativeBase.load(context);
}
