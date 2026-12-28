// The way into the sky and out of it on a page: a click starts a flight against bots, Escape asks before the pilot leaves, and the menu comes back.
export default class StartTests {
    async testAPilotFliesAndComesBackToTheMenu(page) {
        await page.waitFor("Fly now");
        await page.click("Training");
        await page.waitForStart("Rank 1");
        await page.saveScreenshot("sky");

        await page.press("Escape");
        await page.click("Stay");
        await page.waitForNo("Leave the sky?");

        await page.click("Leave the match");
        await page.click("Leave");
        await page.waitFor("Fly now");
    }

    async testAPilotPicksAPlaneAndOpensTheScreenOfADuel(page) {
        await page.waitFor("Fly now");
        await page.click("Next plane");
        await page.click("Duel");
        await page.waitFor("Invite a friend");
        await page.saveScreenshot("duel");
        await page.click("Back");
        await page.waitFor("Fly now");
    }
}
