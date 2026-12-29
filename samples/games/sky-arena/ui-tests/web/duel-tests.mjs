// Two pilots on two pages meet at the server of the tests and fly a duel, from the first button of the menu to the end of the match.
export default class DuelTests {
    static launchArguments = ["--server", "127.0.0.1"];
    // Nobody steers in the test, so a round lasts until the planes meet, within a minute of play. Two pages that draw without a GPU play slower than the clock.
    static kDuelSeconds = 420;

    // The guns of one pilot fire by themselves and the other one never fires, so the same pilot wins every round.
    async testTwoPilotsFlyADuelToItsEnd(page) {
        await page.click("Settings");
        await page.click("Your name");
        await page.press("End");
        await page.type("7");
        await page.press("Enter");
        await page.click("Guns fire by themselves");
        await page.click("Back");
        await DuelTests.find(page);
        await page.waitFor("Looking for another pilot");

        const other = await page.openBeside();
        await DuelTests.find(other);
        for (const pilot of [page, other]) {
            await pilot.waitFor("First to 3");
        }
        await page.saveScreenshot("duel-sky");

        for (const pilot of [page, other]) {
            await pilot.waitFor("Pilot7 wins!", DuelTests.kDuelSeconds);
        }
        await page.saveScreenshot("duel-end");
    }

    async testAFriendJoinsWithTheCodeAndLeaves(page) {
        await page.click("Duel");
        await page.click("Invite a friend");
        await page.waitFor("Tell your friend this code");
        const code = await page.waitUntil("The page shows no invite code.", async () => (await page.elements()).map((element) => element.name).find((name) => /^[A-Z0-9]{6}$/.test(name)));

        const friend = await page.openBeside();
        await friend.click("Duel");
        await friend.click("Invite code");
        await friend.type(code.toLowerCase());
        await friend.click("Join");
        for (const pilot of [page, friend]) {
            await pilot.waitFor("First to 3");
        }

        await friend.click("Leave the match");
        await friend.click("Leave");
        await friend.waitFor("Fly now");
        await page.waitFor("The connection to the other side ended.");
        await page.click("Back");
        await page.waitFor("Fly now");
    }

    // Presses the buttons of somebody who wants a duel with whoever plays now.
    static async find(page) {
        await page.click("Duel");
        await page.click("Find other pilots");
    }
}
