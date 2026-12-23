from collections.abc import Sequence
from pathlib import Path

import pytest

from haylen.content.vertex_animation_bake import VertexAnimationBake
from haylen.core.errors.invalid_option_error import InvalidOptionError
from tests.support.tooling_fixture import ToolingFixture


class VertexAnimationBakeTest:
    """The baking of vertex animations checks the model, the output, the clips and the options it hands the model tool, which does the work."""

    class RecordingTool:
        """A model tool that records the arguments of every command and reports one line."""

        def __init__(self) -> None:
            self.calls: list[list[object]] = []

        def capture(self, arguments: Sequence[object]) -> str:
            self.calls.append(list(arguments))
            return 'Baked the clip "idle" of 2.00 seconds into 60 frames.\n'

    @staticmethod
    def app(tmp_path: Path) -> Path:
        app = ToolingFixture(tmp_path).app({})
        (app / "content" / "models").mkdir(parents=True)
        (app / "content" / "models" / "fan.glb").write_bytes(b"glTF")
        return app

    def test_writes_beside_the_model_without_options(self, tmp_path: Path):
        app = VertexAnimationBakeTest.app(tmp_path)
        tool = VertexAnimationBakeTest.RecordingTool()
        report = VertexAnimationBake(tool).bake(app, "models/fan.glb", None, None, None, None, None, None, False)
        assert report.startswith("Baked the clip")
        assert tool.calls == [["vertex-animation", "--app", app, "--model", "models/fan.glb", "--output", "models/fan.vertexanimation"]]

    def test_hands_the_tool_every_option(self, tmp_path: Path):
        app = VertexAnimationBakeTest.app(tmp_path)
        tool = VertexAnimationBakeTest.RecordingTool()
        VertexAnimationBake(tool).bake(app, "models/fan.glb", "crowd/fan.vertexanimation", "Fan", "idle,fall", "fall", 24.0, 2, True)
        options = ["--node", "Fan", "--clips", "idle,fall", "--held-clips", "fall", "--frames-per-second", "24", "--levels", 2, "--tangents"]
        assert tool.calls == [["vertex-animation", "--app", app, "--model", "models/fan.glb", "--output", "crowd/fan.vertexanimation", *options]]

    @pytest.mark.parametrize(
        ("change", "message"),
        [
            ({"model": "models/fan.obj"}, 'The model "models/fan.obj" is no glTF file.'),
            ({"output": "models/fan.glb"}, 'The output "models/fan.glb" is no vertex animation in the content of the app.'),
            ({"output": "../fan.vertexanimation"}, 'The output "../fan.vertexanimation" is no vertex animation in the content of the app.'),
            ({"node": " "}, 'The option "--node" takes the name of a node of the model'),
            ({"clips": "idle,,fall"}, 'The option "--clips" takes the names of clips apart by commas'),
            ({"frames_per_second": 0.5}, 'The option "--frames-per-second" takes a number from 1 to 240, not 0.5.'),
            ({"levels": 9}, 'The option "--levels" takes a whole number from 0 to 8, not 9.'),
        ],
    )
    def test_refuses_what_the_tool_cannot_take(self, tmp_path: Path, change: dict[str, object], message: str):
        app = VertexAnimationBakeTest.app(tmp_path)
        tool = VertexAnimationBakeTest.RecordingTool()
        options = {"model": "models/fan.glb", "output": None, "node": None, "clips": None, "held_clips": None, "frames_per_second": None, "levels": None, "tangents": False}
        with pytest.raises(InvalidOptionError) as refusal:
            VertexAnimationBake(tool).bake(app, **(options | change))
        assert message in str(refusal.value)
        assert tool.calls == []
