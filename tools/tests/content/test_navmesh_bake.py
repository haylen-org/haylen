from collections.abc import Sequence
from pathlib import Path

import pytest

from haylen.content.navmesh_bake import NavmeshBake
from haylen.core.errors.invalid_option_error import InvalidOptionError
from tests.support.tooling_fixture import ToolingFixture


class NavmeshBakeTest:
    """The baking of a navigation mesh checks the output, the areas and the names it hands the model tool, which does the work."""

    class RecordingTool:
        """A model tool that records the arguments of every command and reports one line."""

        def __init__(self) -> None:
            self.calls: list[list[object]] = []

        def capture(self, arguments: Sequence[object]) -> str:
            self.calls.append(list(arguments))
            return "Baked 16 triangles into 1 tiles with 9 polygons.\n"

    @staticmethod
    def app(tmp_path: Path) -> Path:
        app = ToolingFixture(tmp_path).app({})
        (app / "content" / "levels").mkdir(parents=True)
        (app / "content" / "levels" / "yard.glb").write_bytes(b"glTF")
        return app

    @staticmethod
    def options(change: dict[str, object]) -> dict[str, object]:
        return {"output": None, "moving": [], "areas": [], "partition": None, "bounds": None, "numbers": {}, "flags": []} | change

    def test_hands_the_tool_only_the_options_that_the_person_gives(self, tmp_path: Path):
        app = NavmeshBakeTest.app(tmp_path)
        tool = NavmeshBakeTest.RecordingTool()
        baker = NavmeshBake(tool)
        baker.bake(app, "levels/yard.glb", **NavmeshBakeTest.options({"numbers": {"--agent-radius": None}}))
        change = {
            "output": "walk/yard.navmesh3d",
            "moving": ["Door", "Lift"],
            "areas": ["Lake=water", "Roof=none"],
            "partition": "layers",
            "bounds": [-20.0, 0.0, -20.0, 20.0, 3.5, 20.0],
            "numbers": {"--agent-radius": 0.4, "--agent-height": None, "--max-obstacles": 32},
            "flags": ["--obstacles"],
        }
        baker.bake(app, "levels/yard.glb", **NavmeshBakeTest.options(change))
        first = ["navmesh", "--app", app, "--model", "levels/yard.glb", "--output"]
        named = ["--moving", "Door,Lift", "--areas", "Lake=water,Roof=none", "--partition", "layers", "--bounds", "-20.0,0.0,-20.0,20.0,3.5,20.0"]
        assert tool.calls == [[*first, "levels/yard.navmesh3d"], [*first, "walk/yard.navmesh3d", *named, "--agent-radius", 0.4, "--max-obstacles", 32, "--obstacles"]]

    @pytest.mark.parametrize(
        ("change", "message"),
        [
            ({"output": "levels/yard.glb"}, 'The output "levels/yard.glb" is no navigation mesh in the content of the app.'),
            ({"output": "../yard.navmesh3d"}, 'The output "../yard.navmesh3d" is no navigation mesh in the content of the app.'),
            ({"moving": ["Door,Lift"]}, 'The option "--moving" takes the name of a node of the model without a comma'),
            ({"areas": ["Lake"]}, 'The option "--area" takes a node of the model with its area'),
        ],
    )
    def test_refuses_what_the_tool_cannot_take(self, tmp_path: Path, change: dict[str, object], message: str):
        tool = NavmeshBakeTest.RecordingTool()
        with pytest.raises(InvalidOptionError) as refusal:
            NavmeshBake(tool).bake(NavmeshBakeTest.app(tmp_path), "levels/yard.glb", **NavmeshBakeTest.options(change))
        assert message in str(refusal.value)
        assert tool.calls == []
