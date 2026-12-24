// The dedicated worker of the Worker mode of the Haylen web runtime. The page side of `haylen-page.js` starts it from next to the runtime script and posts it the canvas as an `OffscreenCanvas`, the options of the page, the bytes of the WebAssembly module that the page downloaded, if any, and the state of the page, and it loads the runtime script, whose engine side of `haylen-runtime.js` answers the page from then on.
class HaylenWorker {
    static receive(event) {
        const message = event.data;
        if (message.type !== "start") {
            throw new Error("The page and the worker of the runtime come from different builds of Haylen, since the page sent \"" + message.type + "\" before it started the worker. Upload every file of the runtime from one build and load the page again.");
        }

        const { wasmBinary, ...options } = message.options;
        self.Module = { canvas: message.canvas, wasmBinary, haylen: { ...options, hosting: "worker", state: message.state } };
        importScripts(message.script);
    }
}

self.onmessage = (event) => HaylenWorker.receive(event);
