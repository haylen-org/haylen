// A note of the type that the plugin "native-demo" declares opens the installed web app, which hears it as "fileOpened" in the test PLG-036 and reads its text from the copy that the page wrote. The space in the name of the note reaches the app as it is.
export default class OpenedFileTests {
    static launchArguments = ["--test", "PLG-036"];

    async testAFileReachesTheAppThatRuns(page) {
        await page.waitFor("Waiting: A file opens the app. No file has opened the app yet.");
        await page.openFile("island note.demonote", "The tide turns at noon.\n");
        await page.waitFor('Pass: A file opens the app. Files: 1. The file "island note.demonote" says "The tide turns at noon.".');
        await page.saveScreenshot("web-file-opened");
    }
}
