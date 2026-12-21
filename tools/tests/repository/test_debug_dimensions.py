import re

from haylen.core.repository import Repository
from tests.support.engine_sources import EngineSources


class DebugDimensionsTest:
    """Every debug drawing of the engine, every item of its statistics and every component type of its nodes that belongs to one dimension carries it in its name, such as the drawing `physics2d`, the item `physics3d` and the component type `body3d`, so the names of the two dimensions never meet."""

    DRAWING = re.compile(r'\bk\w*Drawing\s*=\s*"(?P<name>[^"]*)"')
    DIMENSION_PLUGIN = re.compile(r"\w+(?P<dimension>[23])DPlugin\.hpp")
    ITEMS = re.compile(r"EnumNames<haylen::debug::StatsDisplay::Item>.*?kNames\{\{(?P<entries>.*?)\}\};", re.DOTALL)
    ITEM = re.compile(r'\{"(?P<name>\w+)"')
    COMPONENT = re.compile(r'getName\(\) const noexcept override \{\s*return "(?P<name>[^"]*)";')
    DIMENSION_FOLDER = re.compile(r"/(?P<dimension>[23]d)/")
    STATS_DISPLAY = "engine/include/haylen/debug/StatsDisplay.hpp"
    # The contexts that are of one dimension by nature keep their names, as the guide of the code organization says.
    BY_NATURE = frozenset({"tiled", "gltf"})

    @staticmethod
    def drawings() -> list[tuple[str, str]]:
        return [(path, match.group("name")) for path, text in EngineSources.read().items() for match in DebugDimensionsTest.DRAWING.finditer(text)]

    @staticmethod
    def component_types() -> list[tuple[str, str, str]]:
        found = []
        for path, text in EngineSources.read().items():
            folder = DebugDimensionsTest.DIMENSION_FOLDER.search(path)
            if folder and "ComponentType" in text:
                found.extend((path, folder.group("dimension"), match.group("name")) for match in DebugDimensionsTest.COMPONENT.finditer(text))
        return found

    @staticmethod
    def items() -> list[str]:
        text = (Repository.ROOT / DebugDimensionsTest.STATS_DISPLAY).read_text(encoding="utf-8")
        table = DebugDimensionsTest.ITEMS.search(text)
        return [match.group("name") for match in DebugDimensionsTest.ITEM.finditer(table.group("entries"))] if table else []

    @staticmethod
    def dimension_contexts() -> set[str]:
        include = Repository.ENGINE / "include" / "haylen"
        shared = {folder.name for folder in include.iterdir() if folder.is_dir()}
        contexts = {folder.name for dimension in ("2d", "3d") for folder in (include / dimension).iterdir() if folder.is_dir()}
        return contexts - shared - DebugDimensionsTest.BY_NATURE

    def test_finds_the_drawings_the_items_and_the_component_types(self):
        assert {name for _, name in DebugDimensionsTest.drawings()} >= {"physics2d", "bounds2d"}
        assert "frameRate" in DebugDimensionsTest.items()
        assert {name for _, _, name in DebugDimensionsTest.component_types()} >= {"sprite2d", "sound3d"}

    def test_every_drawing_of_the_engine_carries_its_dimension(self):
        wrong = []
        for path, name in DebugDimensionsTest.drawings():
            plugin = DebugDimensionsTest.DIMENSION_PLUGIN.fullmatch(path.rsplit("/", 1)[-1])
            dimensions = (f"{plugin.group('dimension')}d",) if plugin else ("2d", "3d")
            if not name.endswith(dimensions):
                wrong.append(f'{path} names the drawing "{name}" without the dimension of what it draws')
        assert wrong == [], f"These debug drawings lack their dimension: {sorted(wrong)}."

    def test_every_item_of_a_dimension_carries_it(self):
        contexts = DebugDimensionsTest.dimension_contexts()
        wrong = [name for name in DebugDimensionsTest.items() if any(name.startswith(context) for context in contexts) and not name.endswith(("2d", "3d"))]
        assert wrong == [], f"These items of the statistics belong to a dimension and lack it: {sorted(wrong)}."

    def test_every_component_type_of_a_dimension_carries_it(self):
        wrong = [f'{path} names the component type "{name}" without "{dimension}"' for path, dimension, name in DebugDimensionsTest.component_types() if not name.endswith(dimension)]
        assert wrong == [], f"These component types belong to a dimension and lack it: {sorted(wrong)}."
