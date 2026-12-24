import { Build } from "./build.js";

// The module and the one that it imports beside it change together, so a module of the first build next to one of the second names both.
export default class Badge {
    static kBuild = "first";

    start() {
        console.info(`The web modules of the update check come from the ${Badge.kBuild} and the ${Build.kName} build.`);
    }
}
