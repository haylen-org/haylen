// The mouse and the keys shape the island, and the line over the bar tells what the island heard: it names what the tool of the bar does until the person used it once, and then the next tool to try.
export default class LandTests {
    static launchArguments = ["--hour", "10"];
    // The island reads to screen readers as a play area.
    static kIsland = "The island on its table. Press the land to use the tool, and drag beside it to turn the table.";

    async testAPressOnTheLandRaisesIt(page) {
        await page.waitFor("Press and hold to raise the land");
        await page.click(LandTests.kIsland);
        await page.waitFor("Now pick Rain");
        await page.saveScreenshot("web-island-raised");
    }

    async testTheKeysPickAToolAndUseItUnderTheRing(page) {
        await page.waitFor("Press and hold to raise the land");
        await page.press("e");
        await page.waitFor("Press and hold where it should rain");
        await page.press("e");
        await page.waitFor("Press to drop seeds on land or in water");
        await page.press("q");
        await page.waitFor("Press and hold where it should rain");
        await page.saveScreenshot("web-island-tools");
    }
}
