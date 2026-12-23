from collections.abc import Sequence
from pathlib import Path

import pytest

from haylen.content.boolean_bake import BooleanBake
from haylen.core.errors.invalid_option_error import InvalidOptionError
from tests.support.tooling_fixture import ToolingFixture


class BooleanBakeTest:
    """The baking of a boolean checks the names and the output it hands the model tool, which does the work."""

    class RecordingTool:
        """A model tool that records the arguments of every command and reports one line."""

        def __init__(self) -> None:
            self.calls: list[list[object]] = []

        def capture(self, arguments: Sequence[object]) -> str:
            self.calls.append(list(arguments))
            return "Combined 24 triangles.\n"

    @staticmethod
    def app(tmp_path: Path) -> Path:
        app = ToolingFixture(tmp_path).app({})
        (app / "content" / "models").mkdir(parents=True)
        (app / "content" / "models" / "house.glb").write_bytes(b"glTF")
        return app

    def test_hands_the_tool_both_nodes_and_the_operation(self, tmp_path: Path):
        app = BooleanBakeTest.app(tmp_path)
        tool = BooleanBakeTest.RecordingTool()
        assert BooleanBake(tool).bake(app, "models/house.glb", "Wall", "Door", "subtract", "models/open.glb").startswith("Combined")
        assert tool.calls == [["boolean", "--app", app, "--model", "models/house.glb", "--node", "Wall", "--with", "Door", "--operation", "subtract", "--output", "models/open.glb"]]

    @pytest.mark.parametrize(
        ("node", "other", "output", "message"),
        [
            (" ", "Door", None, 'The option "--node" takes the name of a node of the model'),
            ("Wall", "", None, 'The option "--with" takes the name of a node of the model'),
            ("Wall", "Door", "models/open.gltf", 'Name one such as "models/house-baked.glb".'),
        ],
    )
    def test_refuses_what_the_tool_cannot_take(self, tmp_path: Path, node: str, other: str, output: str | None, message: str):
        app = BooleanBakeTest.app(tmp_path)
        tool = BooleanBakeTest.RecordingTool()
        with pytest.raises(InvalidOptionError) as refusal:
            BooleanBake(tool).bake(app, "models/house.glb", node, other, "union", output)
        assert message in str(refusal.value)
        assert tool.calls == []
