from pathlib import Path, PurePosixPath

from haylen.content.collision_bake import CollisionBake
from haylen.content.model_tool import ModelTool
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.file_suffix import FileSuffix


class VertexAnimationBake:
    """Bakes the clips of a glTF file of an app into a `.vertexanimation` file of its content with the model tool of the desktop SDK, which the app loads as the asset `vertexAnimation3d` to show a crowd of the model."""

    SUFFIX = ".vertexanimation"
    MAX_FRAMES_PER_SECOND = 240
    MAX_LEVELS = 8

    def __init__(self, tool: ModelTool) -> None:
        self.tool = tool

    @staticmethod
    def output_of(model: str, output: str | None) -> str:
        """Returns the path of the file to write in the content, beside the model and named after it without an output, or fails with what to change."""
        if output is None:
            return PurePosixPath(model).with_suffix(VertexAnimationBake.SUFFIX).as_posix()
        target = PurePosixPath(output)
        if target.is_absolute() or ".." in target.parts or target.parts[:1] == ("content",) or FileSuffix.of(target) != VertexAnimationBake.SUFFIX:
            raise InvalidOptionError(f'The output "{output}" is no vertex animation in the content of the app. Name one such as "models/crowd{VertexAnimationBake.SUFFIX}", without "content/".')
        return target.as_posix()

    @staticmethod
    def clip_names(option: str, text: str | None) -> list[str]:
        """Returns the names of an option of clips apart by commas."""
        if text is None:
            return []
        names = text.split(",")
        if not all(name.strip() for name in names):
            raise InvalidOptionError(f'The option "{option}" takes the names of clips apart by commas, such as "walk,cheer".')
        return names

    def bake(self, app: Path, model: str, output: str | None, node: str | None, clips: str | None, held_clips: str | None, frames_per_second: float | None, levels: int | None, tangents: bool) -> str:
        """Bakes the clips of the model and returns the report of the tool."""
        source = CollisionBake.check_model(app, model)
        arguments: list[object] = ["vertex-animation", "--app", app, "--model", source, "--output", VertexAnimationBake.output_of(source, output)]
        if node is not None:
            if not node.strip():
                raise InvalidOptionError('The option "--node" takes the name of a node of the model, such as "Fan".')
            arguments += ["--node", node]
        for option, text in (("--clips", clips), ("--held-clips", held_clips)):
            names = VertexAnimationBake.clip_names(option, text)
            if names:
                arguments += [option, ",".join(names)]
        if frames_per_second is not None:
            if not 1 <= frames_per_second <= VertexAnimationBake.MAX_FRAMES_PER_SECOND:
                raise InvalidOptionError(f'The option "--frames-per-second" takes a number from 1 to {VertexAnimationBake.MAX_FRAMES_PER_SECOND}, not {frames_per_second:g}.')
            arguments += ["--frames-per-second", f"{frames_per_second:g}"]
        if levels is not None:
            if not 0 <= levels <= VertexAnimationBake.MAX_LEVELS:
                raise InvalidOptionError(f'The option "--levels" takes a whole number from 0 to {VertexAnimationBake.MAX_LEVELS}, not {levels}.')
            arguments += ["--levels", levels]
        if tangents:
            arguments.append("--tangents")
        return self.tool.capture(arguments)
