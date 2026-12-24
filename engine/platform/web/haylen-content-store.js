// The content store of a Haylen page, in the private file system of the origin, one folder per app under `haylen-content`. It runs in a worker, where files open with synchronous access handles, and it takes the changes of the runtime in the order they were made, each written before the next one starts. Writes of whole files flush at once, and appends to segments flush when the runtime syncs the segment, which it does before it commits a state, so the state the runtime commits last never reaches the disk before the records it names, and after a change that the browser refuses, such as one past the quota of the origin, it keeps no later change. A tab that finds the files of the store held by another tab of the same app answers that the store cannot open, and its runtime keeps its downloads in memory for that visit.
class HaylenContentStore {
    // The changes after one that the browser refused would write a state whose records never reached the disk, so the store keeps none of them, and the files stay at the last state they hold whole.
    static kChanges = new Set(["write", "append", "flush", "truncate", "remove"]);
    static kOperations = new Set(["open", "write", "append", "flush", "truncate", "remove", "read", "estimate"]);

    static install() {
        const store = new HaylenContentStore();
        self.onmessage = (event) => store.receive(event.data);
    }

    constructor() {
        this.root = null;
        this.handles = new Map();
        this.queue = Promise.resolve();
        this.refused = null;
    }

    // Returns the folder and the name of a file of the store, which uses `/` between folders.
    async locate(name, create) {
        const parts = name.split("/");
        let folder = this.root;
        for (const part of parts.slice(0, -1)) {
            folder = await folder.getDirectoryHandle(part, { create });
        }

        return [folder, parts[parts.length - 1]];
    }

    async handleOf(name, create) {
        if (!this.handles.has(name)) {
            const [folder, file] = await this.locate(name, create);
            const handle = await (await folder.getFileHandle(file, { create })).createSyncAccessHandle();
            this.handles.set(name, handle);
        }

        return this.handles.get(name);
    }

    closeHandle(name) {
        const handle = this.handles.get(name);
        if (handle) {
            handle.close();
            this.handles.delete(name);
        }
    }

    static async available() {
        const estimate = await navigator.storage.estimate();
        return Math.max(0, (estimate.quota || 0) - (estimate.usage || 0));
    }

    // Lists every file under a folder with its path from the root of the store.
    static async walk(folder, prefix, found) {
        for await (const [name, entry] of folder.entries()) {
            if (entry.kind === "directory") {
                await HaylenContentStore.walk(entry, prefix + name + "/", found);
            } else {
                found.push(prefix + name);
            }
        }

        return found;
    }

    // Opens the folder of an app and answers with its small files whole and the sizes of its segments, which the runtime reads in only when it needs them.
    async open({ identifier }) {
        const storage = await navigator.storage.getDirectory();
        this.root = await (await storage.getDirectoryHandle("haylen-content", { create: true })).getDirectoryHandle(identifier, { create: true });
        const files = [];
        const segments = {};
        for (const name of await HaylenContentStore.walk(this.root, "", [])) {
            const handle = await this.handleOf(name, false);
            if (name.startsWith("segments/")) {
                segments[name] = handle.getSize();
                continue;
            }

            const bytes = new Uint8Array(handle.getSize());
            handle.read(bytes, { at: 0 });
            files.push({ name, bytes });
        }

        return { files, segments, available: await HaylenContentStore.available() };
    }

    async write({ name, bytes }) {
        const handle = await this.handleOf(name, true);
        handle.truncate(0);
        handle.write(bytes, { at: 0 });
        handle.flush();
    }

    async append({ name, bytes }) {
        const handle = await this.handleOf(name, true);
        handle.write(bytes, { at: handle.getSize() });
    }

    async flush({ name }) {
        this.handles.get(name)?.flush();
    }

    async truncate({ name, size }) {
        const handle = await this.handleOf(name, true);
        handle.truncate(size);
        handle.flush();
    }

    // A file that is already gone counts as removed.
    async remove({ name }) {
        this.closeHandle(name);

        try {
            const [folder, file] = await this.locate(name, false);
            await folder.removeEntry(file);
        } catch (error) {
            if (error.name !== "NotFoundError") {
                throw error;
            }
        }
    }

    async read({ name, offset, size }) {
        const handle = await this.handleOf(name, false);
        const bytes = new Uint8Array(size);
        const read = handle.read(bytes, { at: offset });
        return { bytes: read === size ? bytes : null };
    }

    async estimate() {
        return { available: await HaylenContentStore.available() };
    }

    receive(message) {
        this.queue = this.queue.then(() => this.apply(message));
    }

    async apply(message) {
        if (this.refused && HaylenContentStore.kChanges.has(message.op)) {
            self.postMessage({ op: message.op, id: message.id, size: message.size, ok: false, quota: this.refused.quota, message: this.refused.message });
            return;
        }

        try {
            if (!HaylenContentStore.kOperations.has(message.op)) {
                throw new Error("The runtime and its file \"haylen-content-store.js\" come from different builds of Haylen, since the file does not know the change \"" + message.op + "\". Upload every file of the runtime from one build and load the page again.");
            }

            const result = (await this[message.op](message)) || {};
            const transfer = result.bytes ? [result.bytes.buffer] : result.files ? result.files.map((file) => file.bytes.buffer) : [];
            self.postMessage({ op: message.op, id: message.id, size: message.size, ok: true, ...result }, transfer);
        } catch (error) {
            const failure = { quota: error.name === "QuotaExceededError", held: error.name === "NoModificationAllowedError", message: String(error.message || error) };
            if (HaylenContentStore.kChanges.has(message.op)) {
                this.refused = failure;
            }

            self.postMessage({ op: message.op, id: message.id, size: message.size, ok: false, ...failure });
        }
    }
}

HaylenContentStore.install();
