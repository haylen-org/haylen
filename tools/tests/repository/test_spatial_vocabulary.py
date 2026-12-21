from typing import ClassVar

from haylen.core.repository import Repository
from tests.support.lua_reference_names import LuaReferenceNames


class SpatialVocabularyTest:
    """Every name of the Lua reference of the spatial structures of 2D, its functions, methods, parameters, properties and options, is a name of the reference of 3D once its dimension leaves it and its flat words become solid ones, such as `queryCircle` and `querySphere`, and the other way round, so the two dimensions name one idea with one word, and only the ideas that one dimension alone has keep words of their own, each listed here with the reason."""

    TWO_D = "docs/lua-api/spatial2d.md"
    THREE_D = "docs/lua-api/spatial3d.md"
    # The words of 2D that name the same idea as a word of 3D: a circle is the flat sphere, a rectangle the flat box and a quadtree the flat octree.
    FLAT_WORDS: ClassVar[tuple[tuple[str, str], ...]] = (("QuadTree", "Octree"), ("Circle", "Sphere"), ("Rect", "Box"))
    TWO_D_ONLY_TYPES: ClassVar[dict[str, str]] = {
        "CellGrid": "The grid algorithms of 2D games work on a grid of integer cells, such as a tile map, which 3D has no counterpart of.",
        "UnionFind": "The union-find joins the regions of a grid of cells, such as islands, which 3D has no counterpart of.",
        "OverlapWorld": "An overlap world finds the boxes of fighters that reach each other, for games of 2D that resolve their own hits.",
    }
    THREE_D_ONLY_TYPES: ClassVar[dict[str, str]] = {
        "Bvh": "A hierarchy built by the surface area heuristic serves the static content of 3D scenes, which 2D finds with its other structures.",
        "MeshBvh": "The triangles of a mesh are 3D by nature.",
    }
    TWO_D_ONLY: ClassVar[dict[str, frozenset[str]]] = {
        "The grid algorithms of 2D games, ray casts on solid cells, lines and circles of cells, field of view, visibility polygons, flood fills and connected regions, work on the cells and the walls of a flat map.": frozenset(
            {"raycastGrid", "line", "fieldOfView", "visibilityPolygon", "floodFill", "components", "background", "diagonal", "grid", "origin", "walls", "x", "y", "x1", "y1", "x2", "y2"}
        ),
    }
    THREE_D_ONLY: ClassVar[dict[str, frozenset[str]]] = {
        "A camera of 3D culls what it sees with a frustum, while a camera of 2D sees a rectangle that `query` takes.": frozenset({"queryFrustum", "frustum"}),
        "The cells of a loose octree reach past their edges, so an entry of 3D, which moves along one more axis, changes cell less often.": frozenset({"looseness"}),
    }

    @staticmethod
    def names(relative: str) -> dict[str, set[str]]:
        """Returns each name of a reference without its dimension, with the parameters of its functions, and the sections that name it."""
        return LuaReferenceNames.read(Repository.ROOT / relative, parameters=True)

    @staticmethod
    def translate(name: str, words: tuple[tuple[str, str], ...]) -> str:
        """Returns the name with each word of the pairs replaced, the capitalized word anywhere and the lowercase word at its start."""
        for word, other in words:
            name = name.replace(word, other)
            lowercase, other_lowercase = word[0].lower() + word[1:], other[0].lower() + other[1:]
            if name.startswith(lowercase):
                name = other_lowercase + name[len(lowercase) :]
        return name

    @staticmethod
    def solid(name: str) -> str:
        return SpatialVocabularyTest.translate(name, SpatialVocabularyTest.FLAT_WORDS)

    @staticmethod
    def flat(name: str) -> str:
        return SpatialVocabularyTest.translate(name, tuple((solid, flat) for flat, solid in SpatialVocabularyTest.FLAT_WORDS))

    @staticmethod
    def alone(words: dict[str, frozenset[str]]) -> frozenset[str]:
        return frozenset().union(*words.values())

    @staticmethod
    def outside(own: dict[str, set[str]], other: dict[str, set[str]], translated: dict[str, str], only: frozenset[str], types: dict[str, str]) -> list[str]:
        """Returns the names of one reference that the other reference lacks, besides the words and the types of one dimension alone."""
        outside = []
        for name, sections in own.items():
            if translated[name] in other or name in only or types.keys() >= sections:
                continue
            outside.append(f"{name} of {', '.join(sorted(sections))}")
        return sorted(outside)

    def test_reads_the_names_of_both_references(self):
        two_d = SpatialVocabularyTest.names(SpatialVocabularyTest.TWO_D)
        three_d = SpatialVocabularyTest.names(SpatialVocabularyTest.THREE_D)
        assert {"newQuadTree", "queryCircle", "circleOf", "boundsOf", "setAll", "raycast", "kNearest", "maxDistance", "limit"} <= two_d.keys()
        assert {"newOctree", "querySphere", "sphereOf", "boundsOf", "setAll", "raycast", "kNearest", "maxDistance", "limit"} <= three_d.keys()

    def test_every_word_of_2d_is_a_word_of_3d(self):
        two_d = SpatialVocabularyTest.names(SpatialVocabularyTest.TWO_D)
        three_d = SpatialVocabularyTest.names(SpatialVocabularyTest.THREE_D)
        translated = {name: SpatialVocabularyTest.solid(name) for name in two_d}
        only = SpatialVocabularyTest.alone(SpatialVocabularyTest.TWO_D_ONLY)
        outside = SpatialVocabularyTest.outside(two_d, three_d, translated, only, SpatialVocabularyTest.TWO_D_ONLY_TYPES)
        assert outside == [], (
            f"These names of the Lua reference of the spatial structures of 2D name no idea of 3D: {outside}. Use the word of 3D for the same idea, or list an idea that 2D alone has with its reason."
        )

    def test_every_word_of_3d_is_a_word_of_2d(self):
        two_d = SpatialVocabularyTest.names(SpatialVocabularyTest.TWO_D)
        three_d = SpatialVocabularyTest.names(SpatialVocabularyTest.THREE_D)
        translated = {name: SpatialVocabularyTest.flat(name) for name in three_d}
        only = SpatialVocabularyTest.alone(SpatialVocabularyTest.THREE_D_ONLY)
        outside = SpatialVocabularyTest.outside(three_d, two_d, translated, only, SpatialVocabularyTest.THREE_D_ONLY_TYPES)
        assert outside == [], (
            f"These names of the Lua reference of the spatial structures of 3D name no idea of 2D: {outside}. Use the word of 2D for the same idea, or list an idea that 3D alone has with its reason."
        )

    def test_every_type_of_one_dimension_has_its_type_in_the_other(self):
        two_d = {section for sections in SpatialVocabularyTest.names(SpatialVocabularyTest.TWO_D).values() for section in sections}
        three_d = {section for sections in SpatialVocabularyTest.names(SpatialVocabularyTest.THREE_D).values() for section in sections}
        missing_in_three_d = sorted(section for section in two_d - SpatialVocabularyTest.TWO_D_ONLY_TYPES.keys() if SpatialVocabularyTest.solid(section) not in three_d)
        missing_in_two_d = sorted(section for section in three_d - SpatialVocabularyTest.THREE_D_ONLY_TYPES.keys() if SpatialVocabularyTest.flat(section) not in two_d)
        assert missing_in_three_d == [], f"These types of the spatial structures of 2D have no type in 3D: {missing_in_three_d}."
        assert missing_in_two_d == [], f"These types of the spatial structures of 3D have no type in 2D: {missing_in_two_d}."

    def test_every_word_of_one_dimension_alone_is_still_a_word_of_that_dimension_alone(self):
        two_d = SpatialVocabularyTest.names(SpatialVocabularyTest.TWO_D)
        three_d = SpatialVocabularyTest.names(SpatialVocabularyTest.THREE_D)
        stale_two_d = sorted(name for name in SpatialVocabularyTest.alone(SpatialVocabularyTest.TWO_D_ONLY) if name not in two_d or SpatialVocabularyTest.solid(name) in three_d)
        stale_three_d = sorted(name for name in SpatialVocabularyTest.alone(SpatialVocabularyTest.THREE_D_ONLY) if name not in three_d or SpatialVocabularyTest.flat(name) in two_d)
        assert stale_two_d == [], f"These words of 2D alone are no longer names of 2D only: {stale_two_d}. Take them out of the list."
        assert stale_three_d == [], f"These words of 3D alone are no longer names of 3D only: {stale_three_d}. Take them out of the list."
        sections_two_d = {section for sections in two_d.values() for section in sections}
        sections_three_d = {section for sections in three_d.values() for section in sections}
        missing = sorted((SpatialVocabularyTest.TWO_D_ONLY_TYPES.keys() - sections_two_d) | (SpatialVocabularyTest.THREE_D_ONLY_TYPES.keys() - sections_three_d))
        assert missing == [], f"These types of one dimension alone have no section in their reference: {missing}."
