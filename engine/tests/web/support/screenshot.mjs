import { inflateSync } from "node:zlib";

// The screenshots of a page, which a check decodes here, never in the page, whose canvas of its own would share the GPU of the browser with the app it checks.
export class Screenshot {
    // Takes a screenshot of the page and returns its pixels as RGB values, read by their place.
    static async capture(session) {
        const { data } = await session.send("Page.captureScreenshot", { format: "png" });
        return Screenshot.decode(Buffer.from(data, "base64"));
    }

    // The screenshot is an 8-bit PNG with or without alpha, whose rows each start with their filter.
    static decode(file) {
        const chunks = [];
        let width = 0;
        let height = 0;
        let channels = 4;
        for (let offset = 8; offset < file.length; ) {
            const length = file.readUInt32BE(offset);
            const type = file.toString("latin1", offset + 4, offset + 8);
            const body = file.subarray(offset + 8, offset + 8 + length);
            if (type === "IHDR") {
                width = body.readUInt32BE(0);
                height = body.readUInt32BE(4);
                channels = body[9] === 6 ? 4 : 3;
            } else if (type === "IDAT") {
                chunks.push(body);
            }

            offset += length + 12;
        }

        const filtered = inflateSync(Buffer.concat(chunks));
        const stride = width * channels;
        const pixels = Buffer.alloc(stride * height);
        for (let row = 0; row < height; row += 1) {
            const filter = filtered[row * (stride + 1)];
            for (let index = 0; index < stride; index += 1) {
                const value = filtered[row * (stride + 1) + 1 + index];
                const left = index >= channels ? pixels[row * stride + index - channels] : 0;
                const up = row > 0 ? pixels[(row - 1) * stride + index] : 0;
                const corner = row > 0 && index >= channels ? pixels[(row - 1) * stride + index - channels] : 0;
                const guess = left + up - corner;
                const nearest = Math.abs(guess - left) <= Math.abs(guess - up) && Math.abs(guess - left) <= Math.abs(guess - corner) ? left : Math.abs(guess - up) <= Math.abs(guess - corner) ? up : corner;
                const predicted = [0, left, up, (left + up) >> 1, nearest][filter];
                pixels[row * stride + index] = (value + predicted) & 0xff;
            }
        }

        return (x, y) => [...pixels.subarray((y * width + x) * channels, (y * width + x) * channels + 3)];
    }

    static near(pixel, color) {
        return pixel.every((value, index) => Math.abs(value - color[index]) <= 4);
    }
}
