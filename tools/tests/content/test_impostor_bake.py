from collections.abc import Sequence
from pathlib import Path

import pytest

from haylen.content.impostor_bake import ImpostorBake
from haylen.core.errors.invalid_option_error import InvalidOptionError
from tests.support.tooling_fixture import ToolingFixture


class ImpostorBakeTest:
    """The baking of impostors checks the model, the output and the options it hands the model tool, which does the work."""

    class RecordingTool:
        """A model tool that records the arguments of every command and reports one line."""

        def __init__(self) -> None:
            self.calls: list[list[object]] = []

        def capture(self, arguments: Sequence[object]) -> str:
            self.calls.append(list(arguments))
            return 'Wrote the impostor into "models/tree-impostor.glb" in 4096 bytes.\n'

    @staticmethod
    def app(tmp_path: Path) -> Path:
        app = ToolingFixture(tmp_path).app({})
        (app / "content" / "models").mkdir(parents=True)
        (app / "content" / "models" / "tree.glb").write_bytes(b"glTF")
        return app

    @pytest.mark.parametrize(
        ("options", "arguments"),
        [
            ((None, None, None, None, False), ["models/tree-impostor.glb"]),
            (("far/tree.glb", "Tree", 16, 256, True), ["far/tree.glb", "--node", "Tree", "--views", 16, "--view-size", 256, "--hemisphere"]),
        ],
    )
    def test_hands_the_tool_the_output_and_every_option(self, tmp_path: Path, options: tuple[object, ...], arguments: list[object]):
        app = ImpostorBakeTest.app(tmp_path)
        tool = ImpostorBakeTest.RecordingTool()
        report = ImpostorBake(tool).bake(app, "models/tree.glb", *options)
        assert report.startswith("Wrote the impostor")
        assert tool.calls == [["impostors", "--app", app, "--model", "models/tree.glb", "--output", *arguments]]

    @pytest.mark.parametrize(
        ("change", "message"),
        [
            ({"model": "models/tree.obj"}, 'The model "models/tree.obj" is no glTF file.'),
            ({"output": "models/tree.png"}, 'The output "models/tree.png" is no GLB file in the content of the app.'),
            ({"output": "../tree.glb"}, 'The output "../tree.glb" is no GLB file in the content of the app.'),
            ({"output": "models/tree.glb"}, 'The output "models/tree.glb" is the model itself.'),
            ({"node": " "}, 'The option "--node" takes the name of a node of the model'),
            ({"views": 1}, 'The option "--views" takes a whole number from 2 to 64, not 1.'),
            ({"view_size": 2048}, 'The option "--view-size" takes a whole number from 16 to 1024, not 2048.'),
        ],
    )
    def test_refuses_what_the_tool_cannot_take(self, tmp_path: Path, change: dict[str, object], message: str):
        app = ImpostorBakeTest.app(tmp_path)
        tool = ImpostorBakeTest.RecordingTool()
        options = {"model": "models/tree.glb", "output": None, "node": None, "views": None, "view_size": None, "hemisphere": False}
        with pytest.raises(InvalidOptionError) as refusal:
            ImpostorBake(tool).bake(app, **(options | change))
        assert message in str(refusal.value)
        assert tool.calls == []
