"""Generates the content of the Tiled tests: the tilesets, the templates, the maps and the world, as files that open and edit in Tiled 1.12.

The images of the tilesets and the backdrops are painted for the project with the "codex" command line, as the art guide in the README of the test project describes, and the tilesets name them with their sizes. The transitions of water, sand, paths, lava and grass are drawn from those paintings by `transitions.py`, the roofs are packed by `pack-roofs.py`, the scenery tileset names the props of the Camera tests, and the sky and the sea behind the maps are drawn by `images.py`.

Run it from the repository with `uv run samples/tests/tools/tiled/generate-content.py`. The same run always writes the same files into `samples/tests/content/tiled`.
"""

from pathlib import Path

from images import TiledImages
from maps_play import MapsPlay
from maps_views import MapsViews
from tiled_json import TiledJson
from tilesets import Tilesets
from transitions import Transitions


class TiledContent:
    """Writes the tilesets, the templates, the maps and the world of the Tiled tests."""

    CONTENT = Path(__file__).resolve().parents[2] / "content" / "tiled"

    @staticmethod
    def write_tilesets() -> None:
        tilesets = TiledContent.CONTENT / "tilesets"
        TiledJson.save(Tilesets.terrain(), tilesets / "terrain.tsj")
        TiledJson.save(Tilesets.props(), tilesets / "props.tsj")
        TiledJson.save(Tilesets.diamonds(), tilesets / "diamonds.tsj")
        TiledJson.save(Tilesets.hexagons(), tilesets / "hexagons.tsj")
        TiledJson.save(Tilesets.scenery(), tilesets / "scenery.tsj")
        TiledJson.save(Tilesets.roofs(), tilesets / "roofs.tsj")
        Transitions.write_image()
        TiledImages.write_sky()
        TiledImages.write_sea()
        TiledJson.save(Transitions.transitions(), tilesets / "transitions.tsj")
        TiledJson.save(Tilesets.lamp_template(), TiledContent.CONTENT / "templates" / "lamp.tj")
        TiledJson.save(Tilesets.sign_template(), TiledContent.CONTENT / "templates" / "sign.tj")

    @staticmethod
    def write_maps() -> None:
        maps = TiledContent.CONTENT / "maps"
        MapsViews.orthogonal(maps)
        MapsViews.diamond_map(maps, "isometric", 16, 16, orientation="isometric")
        MapsViews.diamond_map(maps, "staggered", 12, 28, orientation="staggered", staggeraxis="y", staggerindex="odd")
        MapsViews.hexagonal(maps)
        MapsViews.oblique(maps)
        MapsViews.infinite(maps)
        MapsViews.animations(maps)
        MapsViews.parallax(maps)
        MapsViews.groups(maps)
        MapsViews.world(maps / "world")
        MapsPlay.objects(maps)
        MapsPlay.properties(maps)
        MapsPlay.collision(maps)
        MapsPlay.spawning(maps)
        MapsPlay.ysort(maps)
        MapsPlay.raycasts(maps)
        MapsPlay.garden(TiledContent.CONTENT)

    @staticmethod
    def main() -> None:
        TiledContent.write_tilesets()
        TiledContent.write_maps()
        print(f'Wrote the content of the Tiled tests to "{TiledContent.CONTENT}".')


if __name__ == "__main__":
    TiledContent.main()
