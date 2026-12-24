// Opens the page of the calendar check in a headless browser over its debugging protocol and reads the day that starts the weeks and the clock of a few languages, and the numbers and the month that a browser alone writes in another way than its language, in the log of the page, then prints what happened as JSON. With "told" the browser tells the week of `Intl.Locale`, and with "untold" it does not, as Firefox before 153 does, so the engine takes the first day from the data of the CLDR, and both must read the same calendar.
// Run it with Node: `node calendar-check.mjs <debugging port> <page address> <told|untold>`.
import { DevtoolsSession } from "./support/devtools-session.mjs";

class CalendarCheck {
    // The page of "untold" lacks both the method of the current standard and the property of the earlier browsers.
    static kUntold = `delete Intl.Locale.prototype.getWeekInfo;
        delete Intl.Locale.prototype.weekInfo;`;

    static kWeek = '"getWeekInfo" in Intl.Locale.prototype || "weekInfo" in Intl.Locale.prototype';

    static kLines = {
        "monday for German": 'The calendar check reads the first day monday and the clock h23 for "de".',
        "sunday for American English": 'The calendar check reads the first day sunday and the clock h12 for "en-US".',
        "saturday for the Arabic of Egypt": 'The calendar check reads the first day saturday and the clock h12 for "ar-EG".',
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
            const told = await session.evaluate(CalendarCheck.kWeek);
            session.step("tells the week as its mode asks", told === (mode === "told"));
            for (const [name, line] of Object.entries(CalendarCheck.kLines)) {
                await session.stepOnLine(name, line, { since: 0 });
            }
        }

        DevtoolsSession.print(session.report());
    }
}

await CalendarCheck.run(process.argv.slice(2));
