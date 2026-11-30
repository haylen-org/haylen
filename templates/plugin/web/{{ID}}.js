// Web part of the {{TITLE}} plugin. The page imports this module before the runtime starts and calls its `load` function with the context of the plugin, which hands it to the class of the plugin.
export class {{NAME}}Plugin {
    static load(context) {
        context.register("echo", (params) => {{NAME}}Plugin.echo(context, params));
    }

    // Answers `{{ID}}.echo` with the message it receives, and sends it to the app again as the `{{ID}}.echoed` event.
    static echo(context, params) {
        context.emit("echoed", { message: params.message });
        return { message: params.message };
    }
}

export default function load(context) {
    return {{NAME}}Plugin.load(context);
}
