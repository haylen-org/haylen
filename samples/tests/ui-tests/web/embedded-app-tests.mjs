// A click on the view of the test "Embedded app" reaches the app inside it and gives it the focus, a key then reaches the app, and the button of the project takes the focus back.
export default class EmbeddedAppTests {
    static launchArguments = ["--test", "PLT-015"];
    // The view reads to screen readers as a play area named by the title of the app.
    static kView = "Inside App";

    async testTheViewHandsTheAppItsClicksAndKeysWhileItHasTheFocus(page) {
        await page.waitFor("Pass: The app starts inside the view. The app runs and sent its first message.");
        await page.click(EmbeddedAppTests.kView);
        await page.waitFor("Pass: A press on the view reaches the app. The app heard a press on its window.");
        await page.waitFor("Pass: The app takes the focus. The app hears the keys and the gamepads of the player.");

        await page.press("a");
        await page.waitFor('Pass: Keys reach the app. The app heard the key "a".');
        await page.saveScreenshot("web-embedded-app-focused");

        await page.click("Give the focus back");
        await page.waitFor("Pass: The focus comes back to the project. The app let go of its keys, buttons and fingers.");
        await page.saveScreenshot("web-embedded-app-left");
    }
}
