from typing import ClassVar

from haylen.core.repository import Repository
from tests.support.lua_reference_names import LuaReferenceNames


class NavigationVocabularyTest:
    """Every name of the Lua reference of 2D navigation, its functions, methods, parameters, properties, options, keys and fields, is a name of the Lua reference of 3D navigation once its dimension leaves it, such as `NavMesh2D` and `NavMesh3D`, and every name of 3D is a name of 2D the same way, so the two dimensions name one idea with one word, and only the ideas that one dimension alone has keep words of their own, each listed here with the reason."""

    TWO_D = "docs/lua-api/navigation2d.md"
    THREE_D = "docs/lua-api/navigation3d.md"
    # The words of the flat shapes of 2D that name the solids of 3D.
    SHAPE_WORDS: ClassVar[dict[str, str]] = {"addCircle": "addSphere", "circle": "sphere", "circles": "spheres", "rect": "box"}
    TWO_D_ONLY_TYPES: ClassVar[dict[str, str]] = {
        "NavGrid": "A grid of cells is the shape of the tile maps of 2D, while the worlds of 3D are meshes and open space.",
        "DijkstraMap": "A map of distances fills the cells of a grid of 2D.",
        "FlowField": "A flow field fills the cells of a grid of 2D.",
        "HierarchicalPathfinder": "Hierarchical path finding plans over the clusters of a grid of 2D.",
        "NavGraph": "A graph of waypoints that the app places serves the maps of 2D, while the polygons of a mesh of 3D already join every place an agent reaches.",
        "Avoidance": "Agents of 2D avoid each other without a mesh when a grid path or a flow field guides them, while every agent of 3D walks a mesh or flies through a volume.",
    }
    THREE_D_ONLY_TYPES: ClassVar[dict[str, str]] = {
        "NavVolume": "A navigation volume fills the open space above the ground of a world of 3D for agents that fly or swim, which a flat world does not have.",
        "TeleportArc": "A teleport arc throws a parabola under gravity from a hand or a head of XR onto the floor of a world of 3D and its mesh, which a flat world does not have.",
    }
    TWO_D_ONLY: ClassVar[dict[str, frozenset[str]]] = {
        "The geometry of 2D is flat, so it takes polygons of points, while 3D takes triangles and solids.": frozenset({"addPolygon"}),
        "A box of 2D takes its center and its half extents with a rotation in its options, since `haylen.math` has no turned rectangle, while a box of 3D is an `Obb3D`.": frozenset({"halfExtents"}),
    }
    THREE_D_ONLY: ClassVar[dict[str, frozenset[str]]] = {
        "A mesh of 3D bakes from voxels, which the cell size, the height and the climb, the slope, the regions, the edges, the polygons and the detail of its settings shape, while a mesh of 2D triangulates its polygons exactly.": frozenset(
            {
                "cellHeight",
                "agentHeight",
                "agentRadius",
                "agentMaxClimb",
                "agentMaxSlope",
                "regionMinArea",
                "regionMergeArea",
                "edgeMaxLength",
                "edgeMaxError",
                "polygonMaxVertices",
                "detailSampleDistance",
                "detailSampleMaxError",
                "partition",
                "filterLowObstacles",
                "filterLedges",
                "filterLowCeilings",
            }
        ),
        "A mesh of 3D keeps its tiles as layers for obstacles only when its bake asks for it, since layers cost memory, while every mesh of 2D takes obstacles.": frozenset({"obstacles"}),
        "The geometry of 3D takes the triangles of meshes, terrain as a grid of heights, the solids of physics and volumes between a bottom and a top, which a flat world does not have.": frozenset(
            {"addMesh", "indices", "addHeightfield", "heights", "columns", "rows", "addCapsule", "capsule", "addCylinder", "addVolume", "outline", "bottom", "top", "triangleCount", "vertexCount"}
        ),
        "A volume of 3D bakes into cells of open space and lists them.": frozenset({"buildVolume", "buildVolumeAsync", "cellCount", "cells"}),
        "An agent of 3D jumps over a link on an arc as high as its jump, which a flat world does not have.": frozenset({"jumpHeight"}),
    }

    @staticmethod
    def references() -> tuple[dict[str, set[str]], dict[str, set[str]]]:
        root = Repository.ROOT
        return LuaReferenceNames.read(root / NavigationVocabularyTest.TWO_D, parameters=True), LuaReferenceNames.read(root / NavigationVocabularyTest.THREE_D, parameters=True)

    @staticmethod
    def only(lists: dict[str, frozenset[str]]) -> frozenset[str]:
        return frozenset().union(*lists.values())

    @staticmethod
    def outside(own: dict[str, set[str]], other: dict[str, set[str]], words: dict[str, str], only: dict[str, frozenset[str]], types: dict[str, str]) -> list[str]:
        """Lists the names of one reference that name no idea of the other and that no list of one dimension alone holds."""
        alone = NavigationVocabularyTest.only(only)
        outside = []
        for name, sections in own.items():
            if words.get(name, name) in other or name in alone or types.keys() >= sections:
                continue
            outside.append(f"{name} of {', '.join(sorted(sections))}")
        return sorted(outside)

    @staticmethod
    def stale(own: dict[str, set[str]], other: dict[str, set[str]], words: dict[str, str], only: dict[str, frozenset[str]], types: dict[str, str]) -> list[str]:
        """Lists the words of one dimension alone that its reference no longer names, or that the other reference names too, and the types of one dimension alone without a section."""
        stale = [name for name in NavigationVocabularyTest.only(only) if name not in own or words.get(name, name) in other]
        sections = {section for found in own.values() for section in found}
        stale += [name for name in types if name not in sections]
        return sorted(stale)

    def test_reads_the_names_of_both_references(self):
        two_d, three_d = NavigationVocabularyTest.references()
        shared = {"newSourceGeometry", "buildNavMesh", "buildNavMeshAsync", "decodeNavMesh", "newCrowd", "newAgent", "findPath", "raycast", "addObstacle", "readPositions", "linkTraversal"}
        assert shared <= two_d.keys()
        assert shared <= three_d.keys()

    def test_every_word_of_2d_navigation_is_a_word_of_3d_navigation(self):
        two_d, three_d = NavigationVocabularyTest.references()
        outside = NavigationVocabularyTest.outside(two_d, three_d, NavigationVocabularyTest.SHAPE_WORDS, NavigationVocabularyTest.TWO_D_ONLY, NavigationVocabularyTest.TWO_D_ONLY_TYPES)
        assert outside == [], (
            f"These names of the Lua reference of 2D navigation name no idea of 3D navigation: {outside}. Use the word of 3D for the same idea, or list an idea that 2D alone has with its reason."
        )

    def test_every_word_of_3d_navigation_is_a_word_of_2d_navigation(self):
        two_d, three_d = NavigationVocabularyTest.references()
        words = {solid: flat for flat, solid in NavigationVocabularyTest.SHAPE_WORDS.items()}
        outside = NavigationVocabularyTest.outside(three_d, two_d, words, NavigationVocabularyTest.THREE_D_ONLY, NavigationVocabularyTest.THREE_D_ONLY_TYPES)
        assert outside == [], (
            f"These names of the Lua reference of 3D navigation name no idea of 2D navigation: {outside}. Use the word of 2D for the same idea, or list an idea that 3D alone has with its reason."
        )

    def test_every_word_of_one_dimension_alone_is_still_a_word_of_that_dimension_only(self):
        two_d, three_d = NavigationVocabularyTest.references()
        words = {solid: flat for flat, solid in NavigationVocabularyTest.SHAPE_WORDS.items()}
        stale = NavigationVocabularyTest.stale(two_d, three_d, NavigationVocabularyTest.SHAPE_WORDS, NavigationVocabularyTest.TWO_D_ONLY, NavigationVocabularyTest.TWO_D_ONLY_TYPES)
        stale += NavigationVocabularyTest.stale(three_d, two_d, words, NavigationVocabularyTest.THREE_D_ONLY, NavigationVocabularyTest.THREE_D_ONLY_TYPES)
        assert stale == [], f"These words or types of one dimension alone are no longer names of that dimension only: {stale}. Take them out of their list."
