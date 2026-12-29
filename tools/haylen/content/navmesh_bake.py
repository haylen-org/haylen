from collections.abc import Mapping, Sequence
from pathlib import Path, PurePosixPath
from typing import ClassVar

from haylen.content.collision_bake import CollisionBake
from haylen.content.model_tool import ModelTool
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.file_suffix import FileSuffix


class NavmeshBake:
    """Bakes the ground of the scene that a glTF file of an app shows into a `.navmesh3d` file of its content with the model tool of the desktop SDK, which the app loads as the asset `navMesh3d` to move agents over it."""

    SUFFIX = ".navmesh3d"

    # The options of the tool that take a number, which the tool checks with the values they depend on.
    NUMBERS: ClassVar[tuple[str, ...]] = (
        "--cell-size",
        "--cell-height",
        "--agent-height",
        "--agent-radius",
        "--agent-max-climb",
        "--agent-max-slope",
        "--region-min-area",
        "--region-merge-area",
        "--edge-max-length",
        "--edge-max-error",
        "--polygon-max-vertices",
        "--detail-sample-distance",
        "--detail-sample-max-error",
        "--tile-size",
        "--max-obstacles",
    )

    # The options of the tool that stand alone.
    FLAGS: ClassVar[tuple[str, ...]] = ("--obstacles", "--no-filter-low-obstacles", "--no-filter-ledges", "--no-filter-low-ceilings")

    def __init__(self, tool: ModelTool) -> None:
        self.tool = tool

    @staticmethod
    def output_of(model: str, output: str | None) -> str:
        """Returns the path of the file to write in the content, beside the model and named after it without an output, or fails with what to change."""
        if output is None:
            return PurePosixPath(model).with_suffix(NavmeshBake.SUFFIX).as_posix()
        target = PurePosixPath(output)
        if target.is_absolute() or ".." in target.parts or target.parts[:1] == ("content",) or FileSuffix.of(target) != NavmeshBake.SUFFIX:
            raise InvalidOptionError(f'The output "{output}" is no navigation mesh in the content of the app. Name one such as "levels/harbor{NavmeshBake.SUFFIX}", without "content/".')
        return target.as_posix()

    @staticmethod
    def check_area(text: str) -> str:
        """Returns a node with its area as the tool takes them, or fails with what to change."""
        node, _, area = text.rpartition("=")
        if not node.strip() or not area.strip() or "," in text:
            raise InvalidOptionError(f'The option "--area" takes a node of the model with its area, both without a comma, such as "Lake=water", not "{text}".')
        return text

    def bake(
        self,
        app: Path,
        model: str,
        output: str | None,
        *,
        moving: Sequence[str],
        areas: Sequence[str],
        partition: str | None,
        bounds: Sequence[float] | None,
        numbers: Mapping[str, float | None],
        flags: Sequence[str],
    ) -> str:
        """Bakes the ground of the model and returns the report of the tool. The numbers come by the option of the tool that takes them, and the flags are the options that stand alone."""
        source = CollisionBake.check_model(app, model)
        arguments: list[object] = ["navmesh", "--app", app, "--model", source, "--output", NavmeshBake.output_of(source, output)]
        if any(not node.strip() or "," in node for node in moving):
            raise InvalidOptionError('The option "--moving" takes the name of a node of the model without a comma, such as "Door".')
        if moving:
            arguments += ["--moving", ",".join(moving)]
        if areas:
            arguments += ["--areas", ",".join(NavmeshBake.check_area(text) for text in areas)]
        if partition is not None:
            arguments += ["--partition", partition]
        if bounds is not None:
            arguments += ["--bounds", ",".join(str(number) for number in bounds)]
        for option, value in numbers.items():
            if value is not None:
                arguments += [option, value]
        return self.tool.capture([*arguments, *flags])
