// The way between the page of a check and a server of this machine, which the check cuts as a lift cuts a phone off: nothing passes any more and nobody says goodbye.
import { createSocket } from "node:dgram";
import { connect, createServer } from "node:net";

export class CuttableWire {
    static kHost = "127.0.0.1";

    constructor(port) {
        this.port = port;
        this.cutOff = false;
        this.ends = new Set();
    }

    // Opens a wire to the port of the server, over UDP or TCP, whose own port the page connects to.
    static async open(port, datagrams) {
        const wire = new CuttableWire(port);
        await (datagrams ? wire.carryDatagrams() : wire.carryStreams());
        return wire;
    }

    carryStreams() {
        this.server = createServer((page) => {
            if (this.cutOff) {
                page.resetAndDestroy();
                return;
            }

            const server = connect(this.port, CuttableWire.kHost);
            this.join(page, server);
            this.join(server, page);
        });
        return new Promise((resolve, reject) => {
            this.server.once("error", reject);
            this.server.listen(0, CuttableWire.kHost, () => resolve((this.address = this.server.address().port)));
        });
    }

    // Passes the bytes of one end to the other one and its end with them.
    join(from, to) {
        this.ends.add(from);
        from.pipe(to);
        from.on("error", () => to.destroy());
        from.on("close", () => this.ends.delete(from));
    }

    // Each port of the page gets a socket of its own to the server, as behind the router of a home.
    carryDatagrams() {
        const ways = new Map();
        this.server = createSocket("udp4");
        this.server.on("message", (packet, page) => {
            if (this.cutOff) {
                return;
            }

            if (!ways.has(page.port)) {
                const way = createSocket("udp4");
                way.on("message", (answer) => this.cutOff || this.server.send(answer, page.port, page.address));
                ways.set(page.port, way);
                this.ends.add(way);
            }

            ways.get(page.port).send(packet, this.port, CuttableWire.kHost);
        });
        return new Promise((resolve, reject) => {
            this.server.once("error", reject);
            this.server.bind(0, CuttableWire.kHost, () => resolve((this.address = this.server.address().port)));
        });
    }

    // A TCP connection breaks at once, while datagrams just stop, so the sides notice only by the silence.
    cut() {
        this.cutOff = true;
        for (const end of this.ends) {
            end.resetAndDestroy?.();
        }
    }

    mend() {
        this.cutOff = false;
    }

    close() {
        this.server.close();
        for (const end of this.ends) {
            end.destroy?.() ?? end.close?.();
        }
    }
}
