from collections.abc import Sequence
from pathlib import Path

import pytest

from haylen.content.collision_bake import CollisionBake
from haylen.core.errors.invalid_option_error import InvalidOptionError
from tests.support.tooling_fixture import ToolingFixture


class CollisionBakeTest:
    """The baking of colliders checks the model and the options it hands the content tool, which does the work, and the tool hears the app, the model in the content and the options it was given."""

    class RecordingTool:
        """A content tool that records the arguments of every command and reports one line."""

        def __init__(self) -> None:
            self.calls: list[list[object]] = []

        def capture(self, arguments: Sequence[object]) -> str:
            self.calls.append(list(arguments))
            return "Split the collider of the node 3 into 5 convex hulls.\n"

    @staticmethod
    def app(tmp_path: Path) -> Path:
        app = ToolingFixture(tmp_path).app({})
        (app / "content" / "models").mkdir(parents=True)
        (app / "content" / "models" / "robot.glb").write_bytes(b"glTF")
        return app

    def test_hands_the_tool_the_model_in_the_content_and_the_options(self, tmp_path: Path):
        app = CollisionBakeTest.app(tmp_path)
        tool = CollisionBakeTest.RecordingTool()
        report = CollisionBake(tool).bake(app, "models/robot.glb", "models/robot-baked.glb", 8, None, 32)
        assert report.startswith("Split the collider")
        assert tool.calls == [["collision", "--app", app, "--model", "models/robot.glb", "--output", "models/robot-baked.glb", "--max-hulls", 8, "--max-vertices", 32]]

    def test_keeps_a_model_beside_the_files_that_it_names(self, tmp_path: Path):
        app = CollisionBakeTest.app(tmp_path)
        (app / "content" / "models" / "tank.gltf").write_text('{"buffers": [{"uri": "tank%20hull.bin"}], "extensions": {"KHR_texture_video": {"videos": [{"uri": "screen.mp4"}]}}}', encoding="utf-8")
        tool = CollisionBakeTest.RecordingTool()
        with pytest.raises(InvalidOptionError, match=r'names files beside it, such as "models/tank hull\.bin"'):
            CollisionBake(tool).bake(app, "models/tank.gltf", "baked/tank.gltf", None, None, None)
        assert tool.calls == []
        CollisionBake(tool).bake(app, "models/robot.glb", "baked/robot.glb", None, None, None)
        assert tool.calls == [["collision", "--app", app, "--model", "models/robot.glb", "--output", "baked/robot.glb"]]

    @pytest.mark.parametrize(
        ("model", "output", "hulls", "message"),
        [
            ("content/models/robot.glb", None, None, 'The model "content/models/robot.glb" is no path in the content of the app.'),
            ("models/robot.obj", None, None, 'The model "models/robot.obj" is no glTF file.'),
            ("models/tank.glb", None, None, "The app has no model"),
            ("models/robot.glb", "../robot.glb", None, 'The output "../robot.glb" is no file of the content of the app'),
            ("models/robot.glb", "content/models/robot.glb", None, 'The output "content/models/robot.glb" is no file of the content of the app'),
            ("models/robot.glb", None, 0, 'The option "--max-hulls" takes a whole number above zero, not 0.'),
        ],
    )
    def test_refuses_models_and_options_that_the_tool_cannot_take(self, tmp_path: Path, model: str, output: str | None, hulls: int | None, message: str):
        app = CollisionBakeTest.app(tmp_path)
        tool = CollisionBakeTest.RecordingTool()
        with pytest.raises(InvalidOptionError) as refusal:
            CollisionBake(tool).bake(app, model, output, hulls, None, None)
        assert message in str(refusal.value)
        assert tool.calls == []
