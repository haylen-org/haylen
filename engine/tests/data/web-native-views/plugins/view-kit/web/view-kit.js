// Web part of the plugin of the native views check, which adds the view `panel`: an element of the page with two buttons, one over the other, that sends the event `pressed` with the name of the button that a click pressed and the event `focused` with the name of the button that took the focus of the keyboard.
export class ViewKit {
    static kButtons = ["Inside one", "Inside two"];

    static load(context) {
        context.views.add("panel", (request) => ViewKit.panel(request));
    }

    static panel(request) {
        const element = document.createElement("div");
        element.style.cssText = "display:grid;grid-template-rows:1fr 1fr;gap:8px;padding:8px;background:#20304a;";
        for (const text of ViewKit.kButtons) {
            const button = document.createElement("button");
            button.textContent = text;
            const name = text.toLowerCase();
            button.addEventListener("click", () => request.send("pressed", { name }));
            button.addEventListener("focus", () => request.send("focused", { name }));
            element.appendChild(button);
        }

        return { element };
    }
}

export default function load(context) {
    return ViewKit.load(context);
}
