// A WebSocket server on a free port of this machine that sends every binary message back as it came, for the checks whose app talks to a server. A message is one frame shorter than 64 KiB, as a browser sends it.
import { createHash } from "node:crypto";
import { createServer } from "node:http";

export class EchoServer {
    // The value that RFC 6455 gives every handshake.
    static kGuid = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
    static kBinary = 0x82;
    static kClose = 0x88;

    constructor(server) {
        this.server = server;
        this.address = `ws://127.0.0.1:${server.address().port}`;
    }

    static async start() {
        const server = createServer();
        server.on("upgrade", (request, socket) => EchoServer.accept(request, socket));
        await new Promise((resolve) => server.listen(0, "127.0.0.1", resolve));
        return new EchoServer(server);
    }

    static accept(request, socket) {
        const answer = createHash("sha1").update(request.headers["sec-websocket-key"] + EchoServer.kGuid).digest("base64");
        socket.write(`HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: ${answer}\r\n\r\n`);
        let received = Buffer.alloc(0);
        socket.on("data", (bytes) => {
            received = Buffer.concat([received, bytes]);
            for (let frame = EchoServer.takeFrame(received); frame !== null; frame = EchoServer.takeFrame(received)) {
                received = received.subarray(frame.size);
                EchoServer.answer(socket, frame);
            }
        });
    }

    // Reads the first frame of the bytes, whose payload a browser always masks, or nothing until it arrived whole.
    static takeFrame(bytes) {
        if (bytes.length < 2) {
            return null;
        }

        const long = (bytes[1] & 0x7f) === 126;
        const start = long ? 8 : 6;
        if (bytes.length < start) {
            return null;
        }

        const length = long ? bytes.readUInt16BE(2) : bytes[1] & 0x7f;
        const size = start + length;
        if (bytes.length < size) {
            return null;
        }

        const mask = bytes.subarray(start - 4, start);
        const payload = bytes.subarray(start, size).map((byte, index) => byte ^ mask[index % 4]);
        return { kind: bytes[0], payload, size };
    }

    static answer(socket, { kind, payload }) {
        if (kind === EchoServer.kBinary || kind === EchoServer.kClose) {
            const head = payload.length < 126 ? [kind, payload.length] : [kind, 126, payload.length >> 8, payload.length & 0xff];
            socket.write(Buffer.concat([Buffer.from(head), payload]));
        }

        if (kind === EchoServer.kClose) {
            socket.end();
        }
    }
}
