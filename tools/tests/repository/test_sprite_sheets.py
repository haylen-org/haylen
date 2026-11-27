import json

from haylen_art.png_image import Image
from haylen_art.sprite_frame import SpriteFrame
from haylen_art.sprite_sheets import SpriteSheets


class SpriteSheetTest:
    """Every animated sheet of the samples is declared and its frames hold one pivot, so no animation dances."""

    @staticmethod
    def square(image: Image, left: int, top: int) -> None:
        """Makes a square of 8 pixels of an image 64 pixels wide opaque."""
        for y in range(top, top + 8):
            for x in range(left, left + 8):
                image.pixels[(y * 64 + x) * 4 + 3] = 255

    def test_every_animated_sheet_of_the_samples_is_declared_and_holds_its_pivots(self):
        declared = json.loads(SpriteSheets.MANIFEST.read_text(encoding="utf-8"))["sheets"]
        assert SpriteSheets.undeclared(declared) + SpriteSheets.check(declared) == []

    def test_a_frame_off_the_pivot_of_its_clip_drifts_and_aligned_frames_hold_it(self):
        frames = [SpriteFrame(0, 0, 32, 32), SpriteFrame(32, 0, 32, 32)]
        drifting = Image.blank(64, 32)
        SpriteSheetTest.square(drifting, 12, 12)
        SpriteSheetTest.square(drifting, 32 + 18, 12)
        assert "6.0 pixels sideways" in SpriteSheets.drift(frames, drifting, "center")

        aligned = Image.blank(64, 32)
        SpriteSheetTest.square(aligned, 12, 12)
        SpriteSheetTest.square(aligned, 32 + 12, 12)
        assert SpriteSheets.drift(frames, aligned, "center") is None
