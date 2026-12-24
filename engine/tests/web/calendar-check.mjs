// Opens the page of the calendar check in a headless browser over its debugging protocol and reads the day that starts the weeks and the clock of a few languages, and the numbers and the month that a browser alone writes in another way than its language, in the log of the page, then prints what happened as JSON. With "told" the browser tells the week of `Intl.Locale`, and with "untold" it does not, as Firefox before 153 does, so the engine takes the first day from the data of the CLDR, and both must read the same first days, while the numbers and the month are read with "told" alone.
// Run it with Node: `node calendar-check.mjs <debugging port> <page address> <told|untold>`.
import { DevtoolsSession } from "./support/devtools-session.mjs";

class CalendarCheck {
    // The page of "untold" lacks both the method of the current standard and the property of the earlier browsers.
    static kUntold = `delete Intl.Locale.prototype.getWeekInfo;
        delete Intl.Locale.prototype.weekInfo;`;

    // The first day of the week, which the engine takes from the browser or from the data of the CLDR.
    static kWeeks = {
        "monday for German": 'The calendar check reads the first day monday and the clock h23 for "de".',
        "sunday for American English": 'The calendar check reads the first day sunday and the clock h12 for "en-US".',
        "saturday for the Arabic of Egypt": 'The calendar check reads the first day saturday and the clock h12 for "ar-EG".',
    };

    // What the engine writes in the same way whether or not the browser tells the week.
    static kFormats = {
        "the numbers of a language": "The calendar check writes the numbers 1234 12.345, 0 and 1.2K.",
        "the Greek name of a month": "The calendar check names the month Μάρτιος.",
    };

    static async run([port, url, mode]) {
        const session = await DevtoolsSession.attach(port);
        if (mode === "untold") {
            await session.addScript(CalendarCheck.kUntold);
        }

        await session.navigate(url);

        if (await session.stepOnLine("ready", "The calendar check is ready", { seconds: 60 })) {
            const lines = mode === "told" ? { ...CalendarCheck.kWeeks, ...CalendarCheck.kFormats } : CalendarCheck.kWeeks;
            for (const [name, line] of Object.entries(lines)) {
                await session.stepOnLine(name, line, { since: 0 });
            }
        }

        DevtoolsSession.print(session.report());
    }
}

await CalendarCheck.run(process.argv.slice(2));
