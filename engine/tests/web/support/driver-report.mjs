import { writeFileSync } from "node:fs";

// The report that a driver hands the command that started it, as one JSON document on its output, which ends the driver at once.
export class DriverReport {
    // The number of the standard output. A write to it takes the whole report before it returns, while Node hands what "console.log" writes to a pipe in parts and drops the rest as the process exits.
    static kOutput = 1;

    static print(report) {
        writeFileSync(DriverReport.kOutput, `${JSON.stringify(report)}\n`);
        process.exit(0);
    }
}
