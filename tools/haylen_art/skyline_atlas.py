from haylen_art.png_image import Image


class SkylineAtlas:
    """Packs pictures into one atlas with the skyline method, which drops each picture onto the highest edge of the pictures under it."""

    @staticmethod
    def pack(pieces: dict[str, Image], width: int, gap: int) -> tuple[Image, dict[str, list[int]]]:
        """Drops the pieces from the tallest down onto the skyline of the atlas, each where it rests lowest, and returns the atlas with the region of every piece."""
        order = sorted(pieces, key=lambda name: (-pieces[name].height, -pieces[name].width, name))
        skyline = [0] * width
        regions: dict[str, list[int]] = {}
        for name in order:
            room = pieces[name].width + gap
            x = min(range(0, width - room + 1, gap), key=lambda left: (max(skyline[left : left + room]), left))
            y = max(skyline[x : x + room])
            skyline[x : x + room] = [y + pieces[name].height + gap] * room
            regions[name] = [x, y, pieces[name].width, pieces[name].height]

        atlas = Image.blank(width, max(skyline) - gap)
        for name, (left, top, _, _) in regions.items():
            atlas.paste(pieces[name], left, top)
        return atlas, regions
