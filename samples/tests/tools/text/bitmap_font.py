"""Builds the pages of Haylen Pixel and writes them as ".fnt" bitmap font files, in the text format and in the binary format of version 3."""

import struct
import sys
from collections.abc import Callable
from dataclasses import dataclass
from pathlib import Path

from glyphs import Glyphs

from haylen_art.png_image import Image


class BitmapFont:
    """The pages and the ".fnt" files of Haylen Pixel."""

    @dataclass
    class Char:
        code: int
        x: int
        y: int
        width: int
        height: int
        xoffset: int
        yoffset: int
        xadvance: int

    @staticmethod
    def put(image: Image, x: int, y: int, color: tuple[int, int, int, int]) -> None:
        offset = (y * image.width + x) * 4
        image.pixels[offset : offset + 4] = bytes(color)

    @staticmethod
    def white(row: int) -> tuple[int, int, int, int]:
        return 255, 255, 255, 255

    @staticmethod
    def gold(row: int) -> tuple[int, int, int, int]:
        top, bottom = (255, 243, 160), (255, 138, 30)
        amount = row / (Glyphs.CELL_HEIGHT - 1)
        return (*(round(a + (b - a) * amount) for a, b in zip(top, bottom, strict=True)), 255)

    @staticmethod
    def build(color: Callable[[int], tuple[int, int, int, int]], outline: tuple[int, int, int, int] | None, page_width: int = 128, page_height: int = 64) -> tuple[Image, list[BitmapFont.Char]]:
        """Packs every glyph on one page, cropped to its lit columns. An outline grows each glyph by one pixel on every side."""
        border = 1 if outline else 0
        image = Image.blank(page_width, page_height)
        chars = []
        x, y = 1, 1
        height = Glyphs.CELL_HEIGHT + border * 2
        for character in Glyphs.GLYPHS:
            first, last = Glyphs.columns(character)
            width = last - first + 1
            if width <= 0:
                chars.append(BitmapFont.Char(ord(character), 0, 0, 0, 0, 0, 0, 3))
                continue
            if x + width + border * 2 >= page_width:
                x, y = 1, y + height + 1
            if y + height > page_height:
                sys.exit(f"The glyphs need a page taller than {page_height} pixels, so make the page of the font taller.")
            lit = {(column - first + border, row + border) for column, row in Glyphs.pixels(character)}
            if outline:
                for column, row in lit:
                    for dx in (-1, 0, 1):
                        for dy in (-1, 0, 1):
                            if (column + dx, row + dy) not in lit:
                                BitmapFont.put(image, x + column + dx, y + row + dy, outline)
            for column, row in lit:
                BitmapFont.put(image, x + column, y + row, color(row - border))
            chars.append(BitmapFont.Char(ord(character), x, y, width + border * 2, height, -border, -border, width + 1 + border))
            x += width + border * 2 + 1
        return image, chars

    @staticmethod
    def kernings() -> list[tuple[int, int, int]]:
        return [(ord(first), ord(second), amount) for first, second, amount in Glyphs.KERNINGS]

    @staticmethod
    def write_text_format(path: Path, face: str, page: str, chars: list[BitmapFont.Char], page_size: tuple[int, int]) -> None:
        lines = [
            f'info face="{face}" size={Glyphs.CELL_HEIGHT} bold=0 italic=0 charset="" unicode=1 stretchH=100 smooth=0 aa=1 padding=0,0,0,0 spacing=1,1 outline=0',
            f"common lineHeight={Glyphs.LINE_HEIGHT} base={Glyphs.BASE} scaleW={page_size[0]} scaleH={page_size[1]} pages=1 packed=0 alphaChnl=0 redChnl=0 greenChnl=0 blueChnl=0",
            f'page id=0 file="{page}"',
            f"chars count={len(chars)}",
        ]
        for char in chars:
            lines.append(f"char id={char.code} x={char.x} y={char.y} width={char.width} height={char.height} xoffset={char.xoffset} yoffset={char.yoffset} xadvance={char.xadvance} page=0 chnl=15")
        pairs = BitmapFont.kernings()
        lines.append(f"kernings count={len(pairs)}")
        for first, second, amount in pairs:
            lines.append(f"kerning first={first} second={second} amount={amount}")
        path.write_text("\n".join(lines) + "\n", encoding="utf-8")

    @staticmethod
    def block(kind: int, payload: bytes) -> bytes:
        """Returns one block of the binary format: its kind, its size and its payload."""
        return struct.pack("<BI", kind, len(payload)) + payload

    @staticmethod
    def write_binary_format(path: Path, face: str, page: str, chars: list[BitmapFont.Char], page_size: tuple[int, int]) -> None:
        info = struct.pack("<hBBHBBBBBBBB", Glyphs.CELL_HEIGHT, 0b10, 0, 100, 1, 0, 0, 0, 0, 1, 1, 1) + face.encode() + b"\0"
        common = struct.pack("<HHHHHBBBBB", Glyphs.LINE_HEIGHT, Glyphs.BASE, page_size[0], page_size[1], 1, 0, 0, 0, 0, 0)
        pages = page.encode() + b"\0"
        entries = b"".join(struct.pack("<IHHHHhhhBB", c.code, c.x, c.y, c.width, c.height, c.xoffset, c.yoffset, c.xadvance, 0, 15) for c in chars)
        pairs = b"".join(struct.pack("<IIh", first, second, amount) for first, second, amount in BitmapFont.kernings())
        path.write_bytes(b"BMF\x03" + BitmapFont.block(1, info) + BitmapFont.block(2, common) + BitmapFont.block(3, pages) + BitmapFont.block(4, entries) + BitmapFont.block(5, pairs))
