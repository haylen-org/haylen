from collections.abc import Mapping, Sequence
from pathlib import Path, PurePosixPath
from typing import ClassVar

from haylen.content.collision_bake import CollisionBake
from haylen.content.model_tool import ModelTool
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.model.model_formats import ModelFormats


class LightmapBake:
    """Bakes the light of the scene that a glTF file of an app shows into lightmaps and probes, in a file of its own beside the model, with the model tool of the desktop SDK."""

    # The option of the tool for each number of a bake, with the least and the most that it takes.
    NUMBERS: ClassVar[dict[str, tuple[float, float]]] = {
        "--density": (0.01, 1024),
        "--size": (64, 8192),
        "--samples": (64, 65536),
        "--bounces": (0, 64),
        "--light-radius": (0, 100),
        "--sky-intensity": (0, 1_000_000),
        "--probe-spacing": (0.1, 100),
        "--probe-resolution": (16, 512),
        "--threads": (1, 1024),
    }

    # The options of the tool that stand alone.
    FLAGS: ClassVar[tuple[str, ...]] = ("--directional", "--bicubic", "--light-probes", "--reflection-probes")

    def __init__(self, tool: ModelTool) -> None:
        self.tool = tool

    @staticmethod
    def output_of(model: str, output: str | None) -> str:
        """Returns the path of the file to write in the content, beside the model and named after it without an output, or fails with what to change."""
        source = PurePosixPath(model)
        if output is None:
            return source.with_name(f"{source.stem}-lit{source.suffix}").as_posix()
        target = PurePosixPath(output)
        if not ModelFormats.is_gltf(output) or target.parent != source.parent:
            raise InvalidOptionError(f'The output "{output}" is no glTF file beside the model. Name one such as "{LightmapBake.output_of(model, None)}".')
        if target == source:
            raise InvalidOptionError(f'The output "{output}" is the model itself, which the next bake reads again. Name another file beside it.')
        return target.as_posix()

    def bake(
        self, app: Path, model: str, output: str | None, *, sky: str | None, sky_color: str | None, names: Mapping[str, Sequence[str]], numbers: Mapping[str, float | None], flags: Sequence[str]
    ) -> str:
        """Bakes the lightmaps of the model and returns the report of the tool. The names of nodes and the numbers come by the option of the tool that takes them, and the flags are the options that stand alone."""
        source = CollisionBake.check_model(app, model)
        arguments: list[object] = ["lightmaps", "--app", app, "--model", source, "--output", LightmapBake.output_of(source, output)]
        if sky is not None and sky_color is not None:
            raise InvalidOptionError('A bake takes one sky. Give "--sky" or "--sky-color".')
        for option, value in (("--sky", sky), ("--sky-color", sky_color)):
            if value is not None:
                arguments += [option, value]
        for option, nodes in names.items():
            if any(not node.strip() or "," in node for node in nodes):
                raise InvalidOptionError(f'The option "{option}" takes the name of a node of the model without a comma, such as "Door".')
            if nodes:
                arguments += [option, ",".join(nodes)]
        for option, value in numbers.items():
            low, high = LightmapBake.NUMBERS[option]
            if value is not None:
                if not low <= value <= high:
                    raise InvalidOptionError(f'The option "{option}" takes a number from {low} to {high}, not {value}.')
                arguments += [option, value]
        return self.tool.follow([*arguments, *flags])
