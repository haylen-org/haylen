import re

from haylen.core.repository import Repository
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

    def test_every_context_of_a_dimension_has_its_layer(self):
        folders = {path.name for dimension in ("2d", "3d") for path in (Repository.ROOT / "engine/src" / dimension).iterdir() if path.is_dir()}
        missing = sorted(folders - set(LayerOrderTest.LAYERS))
        assert missing == [], f"These contexts of 2D or 3D have no place in the order of layers: {missing}."

    def test_a_context_includes_only_the_contexts_below_it(self):
        reaching = sorted(f"{name} includes {other}" for name, text in EngineSources.read().items() for other in LayerOrderTest.out_of_order(name, text))
        assert reaching == [], f"These files include a context of their dimension that stands above their own: {reaching}."

    def test_the_scan_finds_an_include_above_its_context(self):
        assert LayerOrderTest.out_of_order("engine/src/2d/tiled/Map2D.cpp", '#include "haylen/2d/physics/World2D.hpp"') == ["physics"]
        assert LayerOrderTest.out_of_order("engine/include/haylen/3d/animation/Clip3D.hpp", '#include "3d/graphics/Renderer3D.hpp"') == ["graphics"]
        assert LayerOrderTest.out_of_order("engine/src/2d/physics/TileCollision2D.cpp", '#include "haylen/2d/tiled/Map2D.hpp"') == []
        assert LayerOrderTest.out_of_order("engine/src/3d/graphics/Renderer3D.cpp", '#include "haylen/2d/physics/World2D.hpp"') == []
        assert LayerOrderTest.out_of_order("engine/lua/src/2d/animation/SkeletonBinding.cpp", '#include "haylen/2d/graphics/Renderer2D.hpp"') == []
