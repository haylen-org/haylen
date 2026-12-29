// Runs the UI tests of an app on the web in a headless browser over its debugging protocol, which "haylen app test <app> --target web" starts: every class that a module `*-tests.mjs` of the folder of the tests exports as its default, or the classes that the arguments name. Each method whose name starts with `test` gets the page of the app, which opens again for each test with the `launchArguments` of its class, and fails with what it throws or with an exception that the page did not catch.
// Run it with Node: `node ui-tests-run.mjs <debugging port> <page address> <folder of the tests> <folder of the screenshots> [class ...]`.
import { readdirSync } from "node:fs";
import { join } from "node:path";
import { pathToFileURL } from "node:url";
import { AppPage } from "./app-page.mjs";

class UiTestsRun {
    static kModule = /-tests\.mjs$/;
    // The last lines of the console of the page that a failed test shows.
    static kShownLines = 40;

    constructor(port, address, output) {
        this.port = port;
        this.address = address;
        this.output = output;
        this.failed = 0;
    }

    // The test classes of the folder that the run takes, in the order of their files.
    static async classes(folder, names) {
        const files = readdirSync(folder).filter((file) => UiTestsRun.kModule.test(file)).sort();
        const modules = await Promise.all(files.map((file) => import(pathToFileURL(join(folder, file)))));
        const classes = modules.map((module, index) => {
            if (typeof module.default !== "function") {
                throw new Error(`The file "${files[index]}" exports no class of tests. Write its class with "export default class".`);
            }
            return module.default;
        });
        const unknown = names.filter((name) => !classes.some((each) => each.name === name));
        if (unknown.length > 0) {
            throw new Error(`The UI tests of the web have no class ${unknown.map((name) => `"${name}"`).join(", ")}. They have ${classes.map((each) => `"${each.name}"`).join(", ")}.`);
        }

        return names.length === 0 ? classes : classes.filter((each) => names.includes(each.name));
    }

    static tests(type) {
        return Object.getOwnPropertyNames(type.prototype).filter((name) => name.startsWith("test"));
    }

    async test(type, name) {
        const title = `${type.name}.${name}`;
        const began = Date.now();
        console.log(`Test ${title} started.`);
        const page = await AppPage.open(this.port, this.address, type.launchArguments ?? [], this.output);
        page.session.onStall = () => {
            console.log(`Test ${title} failed. ${page.session.stalled}`);
            process.exit(1);
        };
        try {
            await new type()[name](page);
            const [exception] = [page, ...page.beside].flatMap((each) => each.session.exceptions);
            if (exception !== undefined) {
                throw new Error(`The page did not catch an exception: ${exception}`);
            }

            console.log(`Test ${title} passed after ${((Date.now() - began) / 1000).toFixed(1)} seconds.`);
        } catch (error) {
            this.failed += 1;
            console.log(`Test ${title} failed. ${error.stack}`);
            for (const each of [page, ...page.beside]) {
                console.log("The last lines of the console of the page follow.");
                for (const line of each.session.log.slice(-UiTestsRun.kShownLines)) {
                    console.log(`    ${line}`);
                }
            }
        }

        await page.close();
    }

    static async run([port, address, folder, output, ...names]) {
        const classes = await UiTestsRun.classes(folder, names);
        const count = classes.reduce((sum, type) => sum + UiTestsRun.tests(type).length, 0);
        if (count === 0) {
            throw new Error('The classes of the UI tests of the web hold no test. Start the name of each test with "test".');
        }

        console.log(`Running ${count} UI tests.`);
        const run = new UiTestsRun(port, address, output);
        for (const type of classes) {
            for (const name of UiTestsRun.tests(type)) {
                await run.test(type, name);
            }
        }

        console.log(`${count - run.failed} UI tests passed and ${run.failed} failed.`);
        process.exit(run.failed === 0 ? 0 : 1);
    }
}

await UiTestsRun.run(process.argv.slice(2));
