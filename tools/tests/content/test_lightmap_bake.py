from collections.abc import Sequence
from pathlib import Path

import pytest

from haylen.content.lightmap_bake import LightmapBake
from haylen.core.errors.invalid_option_error import InvalidOptionError
from tests.support.tooling_fixture import ToolingFixture


class LightmapBakeTest:
    """The baking of lightmaps checks the model, the output and the options it hands the model tool, which does the work."""

    class RecordingTool:
        """A model tool that records the arguments of every command and reports one line."""

        def __init__(self) -> None:
            self.calls: list[list[object]] = []

        def follow(self, arguments: Sequence[object]) -> str:
            self.calls.append(list(arguments))
            return 'Wrote the scene into "models/house-lit.glb" in 4096 bytes.\n'

    @staticmethod
    def bake(folder: Path, tool: RecordingTool, change: dict[str, object]) -> tuple[Path, str]:
        app = ToolingFixture(folder).app({})
        (app / "content" / "models").mkdir(parents=True)
        (app / "content" / "models" / "house.glb").write_bytes(b"glTF")
        options = {"output": None, "sky": None, "sky_color": None, "names": {}, "numbers": {}, "flags": []} | change
        return app, LightmapBake(tool).bake(app, "models/house.glb", options.pop("output"), **options)

    @pytest.mark.parametrize(
        ("change", "arguments"),
        [
            ({}, ["models/house-lit.glb"]),
            (
                {
                    "output": "models/night.glb",
                    "sky_color": "#101828",
                    "names": {"--moving": ["Door", "Fan"], "--real-time": [], "--mixed": ["Sun"], "--room": ["Kitchen", "Hall"]},
                    "numbers": {"--density": 32.0, "--size": None, "--probe-spacing": 1.0},
                    "flags": ["--directional", "--light-probes"],
                },
                [
                    "models/night.glb",
                    "--sky-color",
                    "#101828",
                    "--moving",
                    "Door,Fan",
                    "--mixed",
                    "Sun",
                    "--room",
                    "Kitchen,Hall",
                    "--density",
                    32.0,
                    "--probe-spacing",
                    1.0,
                    "--directional",
                    "--light-probes",
                ],
            ),
        ],
    )
    def test_hands_the_tool_the_output_and_every_option(self, tmp_path: Path, change: dict[str, object], arguments: list[object]):
        tool = LightmapBakeTest.RecordingTool()
        app, report = LightmapBakeTest.bake(tmp_path, tool, change)
        assert report.startswith("Wrote the scene")
        assert tool.calls == [["lightmaps", "--app", app, "--model", "models/house.glb", "--output", *arguments]]

    @pytest.mark.parametrize(
        ("change", "message"),
        [
            ({"output": "models/house.png"}, 'The output "models/house.png" is no glTF file beside the model.'),
            ({"output": "lit/house.glb"}, 'The output "lit/house.glb" is no glTF file beside the model.'),
            ({"output": "models/house.glb"}, 'The output "models/house.glb" is the model itself'),
            ({"sky": "skies/noon.hdr", "sky_color": "#FFFFFF"}, "A bake takes one sky."),
            ({"names": {"--moving": ["Door,Fan"]}}, 'The option "--moving" takes the name of a node'),
            ({"numbers": {"--samples": 1}}, 'The option "--samples" takes a number from 64 to 65536, not 1.'),
        ],
    )
    def test_refuses_what_the_tool_cannot_take(self, tmp_path: Path, change: dict[str, object], message: str):
        tool = LightmapBakeTest.RecordingTool()
        with pytest.raises(InvalidOptionError) as refusal:
            LightmapBakeTest.bake(tmp_path, tool, change)
        assert message in str(refusal.value)
        assert tool.calls == []
