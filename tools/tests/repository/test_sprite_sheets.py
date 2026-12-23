import json

from haylen_art.sprite_sheets import SpriteSheets


class SpriteSheetTest:
    """Every animated sheet of the samples is declared and its frames hold one pivot, so no animation dances."""

    def test_every_animated_sheet_of_the_samples_is_declared_and_holds_its_pivots(self):
        declared = json.loads(SpriteSheets.MANIFEST.read_text(encoding="utf-8"))["sheets"]
        assert SpriteSheets.undeclared(declared) + SpriteSheets.check(declared) == []
