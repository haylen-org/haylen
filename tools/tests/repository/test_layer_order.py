import re

from tests.support.engine_sources import EngineSources


class LayerOrderTest:
    """The contexts of 2D and of 3D stand in one order of layers, from the node trees, the spatial structures and the readers of formats at the bottom, through animation, the lights and graphics, up to the simulation and the contexts that join several others, and a context of a dimension includes only the contexts of its dimension that stand below it, so neither dimension has a cycle and a plugin replaces any context without the ones below it. The Lua modules and the tests join several contexts at once, as the plugins do, so the order binds the core of the engine."""

    LAYERS = ("nodes", "spatial", "gltf", "tiled", "procedural", "animation", "lighting", "graphics", "physics", "navigation", "particles", "terrain")
    FOLDER = re.compile(r"engine/(?:include/haylen|src)/([23]d)/(\w+)/")

    @staticmethod
    def out_of_order(name: str, text: str) -> list[str]:
        """The contexts of its dimension that a file of a context includes and that do not stand below its own."""
        found = LayerOrderTest.FOLDER.match(name)
        if not found:
            return []
        dimension, context = found.groups()
        place = LayerOrderTest.LAYERS.index(context)
        included = re.findall(rf'#\s*include\s*"(?:haylen/)?{dimension}/(\w+)/', text)
        return sorted({other for other in included if other != context and LayerOrderTest.LAYERS.index(other) > place})

    def test_a_context_includes_only_the_contexts_below_it(self):
        reaching = sorted(f"{name} includes {other}" for name, text in EngineSources.read().items() for other in LayerOrderTest.out_of_order(name, text))
        assert reaching == [], f"These files include a context of their dimension that stands above their own: {reaching}."
