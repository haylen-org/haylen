import re

from haylen.core.repository import Repository
from tests.support.tracked_files import TrackedFiles


class SceneWorldsTest:
    """Every physics world and tree of nodes of a sample belongs to a world of `haylen.nodes`, the world of its scene or one that an owner makes with `nodes.newWorld`, so everything a scene builds ends with it. The samples make them only through a world, with `physics2d.world`, `physics3d.world`, `nodes2d.tree` and `nodes3d.tree` in Lua and through the plugins and `nodes::World` in C++."""

    # The ways of making a physics world or a tree that belongs to no world, in Lua and in C++.
    UNOWNED = re.compile(r"\bphysics[23]d\s*\.\s*newWorld\b|\bnodes[23]d\s*\.\s*newTree\b|\bNodeTree[23]D\s*::\s*create\b|make_shared\s*<\s*(?:haylen::)?physics(?:2d::World2D|3d::World)\s*>")
    SOURCES = ("samples/*.lua", "samples/*.cpp", "samples/*.hpp")

    @staticmethod
    def unowned(text: str) -> list[int]:
        """The lines of a source that make a physics world or a tree of nodes outside a world."""
        return [number for number, line in enumerate(text.splitlines(), start=1) if SceneWorldsTest.UNOWNED.search(line)]

    def test_the_scan_finds_worlds_and_trees_made_outside_a_world(self):
        assert SceneWorldsTest.unowned("local world = physics2d.newWorld({gravity = {0, 980}})") == [1]
        assert SceneWorldsTest.unowned("\nself.tree = nodes3d.newTree()") == [2]
        assert SceneWorldsTest.unowned("auto tree = haylen::nodes2d::NodeTree2D::create();") == [1]
        assert SceneWorldsTest.unowned("auto world = std::make_shared<haylen::physics3d::World>(settings, backend, jobs);") == [1]
        assert SceneWorldsTest.unowned("self.world = physics2d.world(scene.world(self), {gravity = {0, 980}})") == []
        assert SceneWorldsTest.unowned("local tree = nodes3d.tree(nodes.newWorld({owner = self}))") == []

    def test_the_samples_make_worlds_and_trees_only_through_a_world(self):
        found = []
        for name in TrackedFiles.names(*SceneWorldsTest.SOURCES):
            text = (Repository.ROOT / name).read_text(encoding="utf-8")
            found += [f"{name}:{number}" for number in SceneWorldsTest.unowned(text)]
        assert found == [], (
            f'These samples make a physics world or a tree of nodes outside a world. Take them from the world of the scene with "scene.world(self)", or from a world that an owner makes with "nodes.newWorld", through "physics2d.world", "physics3d.world", "nodes2d.tree" and "nodes3d.tree": {found}.'
        )
