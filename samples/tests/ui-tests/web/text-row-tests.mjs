// TXT-020: the browser wraps the text of its hidden field at other places than the rows on screen, and the arrow keys still move the caret and the selection by the rows that a person sees. Each row of the area "Rows" holds one word, so the letters typed after the keys tell where the caret went.
export default class TextRowTests {
    static launchArguments = ["--test", "TXT-020"];
    static kLabel = "Rows";
    static kWords = "lighthouse lighthouse lighthouse lighthouse lighthouse";

    async testTheArrowsMoveTheCaretByTheRowsOnScreen(page) {
        await this.startInTheFirstWord(page);
        await page.press("ArrowDown");
        await page.type("abc");
        await page.waitForText(TextRowTests.kLabel, "lighthouse lighthabcouse lighthouse lighthouse lighthouse");
        await this.pressRowEnd(page);
        await page.press("ArrowLeft");
        await page.type("s");
        await page.waitForText(TextRowTests.kLabel, "lighthouse lighthabcouses lighthouse lighthouse lighthouse");
        await page.saveScreenshot("web-text-rows");
    }

    async testShiftMovesTheEndOfTheSelectionThatTheLastKeyMoved(page) {
        await this.startInTheFirstWord(page);
        await this.pressTimes(page, "ArrowDown", 2, ["Shift"]);
        await page.press("ArrowLeft", ["Shift"]);
        await page.type("x");
        await page.waitForText(TextRowTests.kLabel, "lightxthouse lighthouse lighthouse");
    }

    // The app makes the selection of a row that Shift extends, as it selects the word of a double click, and the selected text stays whole.
    async testASelectionOfTheAppKeepsItsText(page) {
        await this.startInTheFirstWord(page);
        await page.press("ArrowDown", ["Shift"]);
        await page.press("ArrowRight");
        await page.type("z");
        await page.waitForText(TextRowTests.kLabel, "lighthouse lightzhouse lighthouse lighthouse lighthouse");
    }

    async testShiftMovesTheStartOfASelectionMadeBackward(page) {
        await this.startInTheFirstWord(page);
        await this.pressTimes(page, "ArrowDown", 2);
        await this.pressTimes(page, "ArrowUp", 2, ["Shift"]);
        await page.press("ArrowRight", ["Shift"]);
        await page.type("x");
        await page.waitForText(TextRowTests.kLabel, "lighthxhouse lighthouse lighthouse");
    }

    // Edits the area and moves the caret behind the first five letters of its first word, from wherever the click placed it.
    async startInTheFirstWord(page) {
        this.apple = await page.session.evaluate('navigator.platform.startsWith("Mac")');
        await page.waitForText(TextRowTests.kLabel, TextRowTests.kWords);
        await page.click(TextRowTests.kLabel);
        await this.pressTimes(page, "ArrowUp", 5);
        await this.pressRowStart(page);
        await this.pressTimes(page, "ArrowRight", 5);
    }

    async pressTimes(page, key, times, held = []) {
        for (let count = 0; count < times; ++count) {
            await page.press(key, held);
        }
    }

    // The keys that go to the ends of a row are those of the system that the browser runs on.
    pressRowStart(page) {
        return this.apple ? page.press("ArrowLeft", ["Meta"]) : page.press("Home");
    }

    pressRowEnd(page) {
        return this.apple ? page.press("ArrowRight", ["Meta"]) : page.press("End");
    }
}
