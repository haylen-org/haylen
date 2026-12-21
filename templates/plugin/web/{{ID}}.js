// Web part of the {{TITLE}} plugin. The page imports this module before the runtime starts, makes the class of the plugin and starts it with the context of the plugin.
export default class {{NAME}}Plugin {
    start(context) {
        context.addHandler("echo", (params) => {{NAME}}Plugin.echo(context, params));
    }

    // Answers `{{ID}}.echo` with the message it receives, and sends it to the app again as the `{{ID}}.echoed` event.
    static echo(context, params) {
        context.emit("echoed", { message: params.message });
        return { message: params.message };
    }
}
