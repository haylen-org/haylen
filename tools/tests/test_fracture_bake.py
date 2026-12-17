from collections.abc import Sequence
from pathlib import Path

import pytest

from haylen.content.fracture_bake import FractureBake
from haylen.core.errors.invalid_option_error import InvalidOptionError
from tests.support.tooling_fixture import ToolingFixture


class FractureBakeTest:
    """The baking of pieces checks the model, the node and the options it hands the content tool, which does the work."""

    class RecordingTool:
        """A content tool that records the arguments of every command and reports one line."""

        def __init__(self) -> None:
            self.calls: list[list[object]] = []

        def capture(self, arguments: Sequence[object]) -> str:
            self.calls.append(list(arguments))
            return "Split the node 2 into 12 pieces.\n"

    @staticmethod
    def app(tmp_path: Path) -> Path:
        app = ToolingFixture(tmp_path).app({})
        (app / "content" / "models").mkdir(parents=True)
        (app / "content" / "models" / "statue.glb").write_bytes(b"glTF")
        return app

    def test_hands_the_tool_the_model_the_node_and_the_options(self, tmp_path: Path):
        app = FractureBakeTest.app(tmp_path)
        tool = FractureBakeTest.RecordingTool()
        report = FractureBake(tool).bake(app, "models/statue.glb", "Statue", None, 16, 3, 20)
        assert report.startswith("Split the node")
        assert tool.calls == [["fracture", "--app", app, "--model", "models/statue.glb", "--node", "Statue", "--pieces", 16, "--seed", 3, "--min-piece-millimeters", 20]]

    @pytest.mark.parametrize(
        ("model", "node", "pieces", "seed", "message"),
        [
            ("models/statue.obj", "Statue", None, None, 'The model "models/statue.obj" is no glTF file.'),
            ("models/statue.glb", " ", None, None, 'The option "--node" takes the name of a node of the model'),
            ("models/statue.glb", "Statue", 1, None, 'The option "--pieces" takes a whole number from 2 to 256, not 1.'),
            ("models/statue.glb", "Statue", None, 0, 'The option "--seed" takes a whole number above zero, not 0.'),
        ],
    )
    def test_refuses_what_the_tool_cannot_take(self, tmp_path: Path, model: str, node: str, pieces: int | None, seed: int | None, message: str):
        app = FractureBakeTest.app(tmp_path)
        tool = FractureBakeTest.RecordingTool()
        with pytest.raises(InvalidOptionError) as refusal:
            FractureBake(tool).bake(app, model, node, None, pieces, seed, None)
        assert message in str(refusal.value)
        assert tool.calls == []
