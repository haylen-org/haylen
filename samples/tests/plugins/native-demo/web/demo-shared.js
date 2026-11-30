// What the web module of the Native Demo plugin and its simulations of SDKs share: the language that every answer names, the rate of the frames of its streams and the failures with a code that its calls throw.
export class NativeDemoShared {
    static kLanguage = "JavaScript";
    static kFramesPerSecond = 30;

    static failure(message, code, data) {
        return Object.assign(new Error(message), { code, data });
    }
}
