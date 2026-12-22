// The editor module of Native Demo, which a web editor starts through the request "plugins" of the editor contract and the site of an app leaves out. It shows the type "native-demo.Engine" of the engine part in the inspector, adds a panel with the tides of the content of the plugin and a command that asks the running app for the type that the engine part registered.
export default class NativeDemoEditor {
    static kTides = "@native-demo/tides.json";

    start(context) {
        context.addInspector("native-demo.Engine", (element) => NativeDemoEditor.describeEngine(element));
        context.addPanel("tides", (element) => NativeDemoEditor.showTides(context, element), { title: "Tides of Native Demo" });
        context.addCommand("engineType", () => NativeDemoEditor.describeType(context), { title: "Describe the type of the engine part of Native Demo" });
    }

    static describeEngine(element) {
        const text = document.createElement("p");
        text.textContent = "The engine part of Native Demo registered this type as the engine started it.";
        element.append(text);
    }

    // The console of the running app reads the content of the plugin, so the panel shows what the app reads.
    static async showTides(context, element) {
        const line = "lua require('json').encode(require('haylen.assets').json('" + NativeDemoEditor.kTides + "').tides)";
        const answer = await context.request("console", { line });
        const list = document.createElement("pre");
        list.textContent = answer.output;
        element.append(list);
    }

    static async describeType(context) {
        const line = "lua require('haylen.types').describe('native-demo.Engine').category";
        const answer = await context.request("console", { line });
        return answer.output;
    }
}
