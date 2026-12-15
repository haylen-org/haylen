// Opens the page of the GPU tests in a headless browser over its debugging protocol, prints what the tests print, writes the images of the scenes that differ from their references, which the page kept, into the output folder, and writes the report of the page as JSON: the status that the tests finished with, or null when they did not finish within the time, and every stop and uncaught exception of the page, whenever it came.
// Run it with Node: `node gpu-tests.mjs <debugging port> <page address> <seconds> <output folder> <report file>`.
import { mkdirSync, writeFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { DevtoolsSession } from "./support/devtools-session.mjs";

class GpuTests {
    static kFinished = /^The GPU tests finished with the status (\d+)\.$/;
    static kStopped = "The GPU tests stopped:";

    constructor(session) {
        this.session = session;
        this.failures = [];
        this.finished = new Promise((resolve) => (this.finish = resolve));
        session.listen("console", (entry) => this.heard(entry.text));
        session.listen("Runtime.exceptionThrown", (params) => this.thrown(params.exceptionDetails));
    }

    heard(text) {
        console.log(text);
        const status = GpuTests.kFinished.exec(text);
        if (status) {
            this.finish(Number(status[1]));
        } else if (text.startsWith(GpuTests.kStopped)) {
            this.failures.push(text);
            this.finish(null);
        }
    }

    thrown(details) {
        const text = details.exception?.description ?? details.text;
        console.log(text);
        this.failures.push(text);
        this.finish(null);
    }

    // The page kept the images by their paths inside its output folder, in a plain object, as its runtime exited.
    async writeDifferences(output) {
        const differences = (await this.session.evaluate("GpuTestsPage.differences")) ?? {};
        for (const [name, data] of Object.entries(differences)) {
            const path = join(output, name);
            mkdirSync(dirname(path), { recursive: true });
            writeFileSync(path, Buffer.from(data, "base64"));
        }
    }

    static async run([port, url, seconds, output, report]) {
        const session = await DevtoolsSession.open(port);
        const tests = new GpuTests(session);
        session.onStall = () => {
            writeFileSync(report, JSON.stringify({ status: null, failures: [...tests.failures, session.stalled] }));
            process.exit(0);
        };
        await session.send("Runtime.enable");
        await session.navigate(url);
        const timeout = DevtoolsSession.pause(Number(seconds) * 1000).then(() => null);
        const status = await Promise.race([tests.finished, timeout]);
        await tests.writeDifferences(output);
        session.socket.close();
        writeFileSync(report, JSON.stringify({ status, failures: tests.failures }));
        process.exit(0);
    }
}

await GpuTests.run(process.argv.slice(2));
