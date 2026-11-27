"""Generates the drawn content of the text tests under `content/text`: Haylen Pixel as a ".fnt" bitmap font in the text format and, with gold glyphs and an outline, in the binary format, and the LCD digits of the grid font. The button prompts and the pictures of rich text are painted for the project with the "codex" command line, as the art guide in the README of the test project describes.

Run it from the repository with `uv run samples/tests/tools/text/generate-content.py`. The same run always writes the same files.
"""

from pathlib import Path

from art import GridFontArt
from bitmap_font import BitmapFont


class TextContent:
    """Writes the bitmap fonts and the grid font of the text tests."""

    CONTENT = Path(__file__).resolve().parents[2] / "content" / "text"
    PAGE_SIZE = (128, 64)
    # The outline grows every glyph of the gold font by a pixel on each side, so its rows need a taller page.
    GOLD_PAGE_SIZE = (128, 72)

    @staticmethod
    def main() -> None:
        page, chars = BitmapFont.build(BitmapFont.white, None, *TextContent.PAGE_SIZE)
        page.write(TextContent.CONTENT / "haylen-pixel-0.png")
        BitmapFont.write_text_format(TextContent.CONTENT / "haylen-pixel.fnt", "Haylen Pixel", "haylen-pixel-0.png", chars, TextContent.PAGE_SIZE)

        page, chars = BitmapFont.build(BitmapFont.gold, (59, 26, 0, 255), *TextContent.GOLD_PAGE_SIZE)
        page.write(TextContent.CONTENT / "haylen-pixel-gold-0.png")
        BitmapFont.write_binary_format(TextContent.CONTENT / "haylen-pixel-gold.fnt", "Haylen Pixel Gold", "haylen-pixel-gold-0.png", chars, TextContent.GOLD_PAGE_SIZE)

        GridFontArt.lcd_digits().write(TextContent.CONTENT / "lcd-digits.png")


if __name__ == "__main__":
    TextContent.main()
