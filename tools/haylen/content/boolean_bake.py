from pathlib import Path

from haylen.content.collision_bake import CollisionBake
from haylen.content.model_tool import ModelTool
from haylen.core.errors.invalid_option_error import InvalidOptionError


class BooleanBake:
    """Combines the meshes of two nodes of a glTF file of an app with the model tool of the desktop SDK, which writes the result into the first node, so an app whose shapes never change needs no plugin that combines meshes while it runs."""

    OPERATIONS = ("union", "subtract", "intersect")

    def __init__(self, tool: ModelTool) -> None:
        self.tool = tool

    def bake(self, app: Path, model: str, node: str, other: str, operation: str, output: str | None) -> str:
        """Combines the node with the other one, into `output` of the content when it is given, and returns the report of the tool."""
        source = CollisionBake.check_model(app, model)
        for option, name in (("--node", node), ("--with", other)):
            if not name.strip():
                raise InvalidOptionError(f'The option "{option}" takes the name of a node of the model, such as "Wall".')
        arguments: list[object] = ["boolean", "--app", app, "--model", source, "--node", node, "--with", other, "--operation", operation]
        if output is not None:
            arguments += ["--output", CollisionBake.check_output(app, source, output)]
        return self.tool.capture(arguments)
