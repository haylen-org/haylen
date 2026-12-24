from pathlib import Path, PurePosixPath

from haylen.content.collision_bake import CollisionBake
from haylen.content.model_tool import ModelTool
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.file_suffix import FileSuffix


class ImpostorBake:
    """Bakes a glTF file of an app into its impostor, a GLB file of its content that shows the model from every side on two triangles, with the model tool of the desktop SDK."""

    SUFFIX = ".glb"
    MIN_VIEWS = 2
    MAX_VIEWS = 64
    MIN_VIEW_SIZE = 16
    MAX_VIEW_SIZE = 1024

    def __init__(self, tool: ModelTool) -> None:
        self.tool = tool

    @staticmethod
    def output_of(model: str, output: str | None) -> str:
        """Returns the path of the file to write in the content, beside the model and named after it without an output, or fails with what to change."""
        source = PurePosixPath(model)
        if output is None:
            return source.with_name(f"{source.stem}-impostor{ImpostorBake.SUFFIX}").as_posix()
        target = PurePosixPath(output)
        if target.is_absolute() or ".." in target.parts or target.parts[:1] == ("content",) or FileSuffix.of(target) != ImpostorBake.SUFFIX:
            raise InvalidOptionError(f'The output "{output}" is no GLB file in the content of the app. Name one such as "models/tree-impostor{ImpostorBake.SUFFIX}", without "content/".')
        if target == source:
            raise InvalidOptionError(f'The output "{output}" is the model itself. Name another file, since the app shows the model up close and its impostor from far away.')
        return target.as_posix()

    def bake(self, app: Path, model: str, output: str | None, node: str | None, views: int | None, view_size: int | None, hemisphere: bool) -> str:
        """Bakes the impostor of the model and returns the report of the tool."""
        source = CollisionBake.check_model(app, model)
        arguments: list[object] = ["impostors", "--app", app, "--model", source, "--output", ImpostorBake.output_of(source, output)]
        if node is not None:
            if not node.strip():
                raise InvalidOptionError('The option "--node" takes the name of a node of the model, such as "Tree".')
            arguments += ["--node", node]
        for option, value, low, high in (("--views", views, ImpostorBake.MIN_VIEWS, ImpostorBake.MAX_VIEWS), ("--view-size", view_size, ImpostorBake.MIN_VIEW_SIZE, ImpostorBake.MAX_VIEW_SIZE)):
            if value is not None:
                if not low <= value <= high:
                    raise InvalidOptionError(f'The option "{option}" takes a whole number from {low} to {high}, not {value}.')
                arguments += [option, value]
        if hemisphere:
            arguments.append("--hemisphere")
        return self.tool.capture(arguments)
