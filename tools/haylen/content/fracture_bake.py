from pathlib import Path

from haylen.content.collision_bake import CollisionBake
from haylen.content.model_tool import ModelTool
from haylen.core.errors.invalid_option_error import InvalidOptionError


class FractureBake:
    """Bakes the pieces of a node of a glTF file of an app with the model tool of the desktop SDK, which splits the convex hull of the mesh of the node into Voronoi cells and writes each one as a mesh and a root node of a scene of its own, which `physics3d.piecesFromGltf` reads."""

    def __init__(self, tool: ModelTool) -> None:
        self.tool = tool

    def bake(self, app: Path, model: str, node: str, output: str | None, pieces: int | None, seed: int | None, min_piece_size: float | None) -> str:
        """Bakes the node of the model, into `output` of the content when it is given, and returns the report of the tool."""
        source = CollisionBake.check_model(app, model)
        if not node.strip():
            raise InvalidOptionError('The option "--node" takes the name of a node of the model, such as "Statue".')
        arguments: list[object] = ["fracture", "--app", app, "--model", source, "--node", node]
        if output is not None:
            arguments += ["--output", CollisionBake.check_output(app, source, output)]
        if pieces is not None and not 2 <= pieces <= 256:
            raise InvalidOptionError(f'The option "--pieces" takes a whole number from 2 to 256, not {pieces}.')
        for option, value in (("--pieces", pieces), ("--seed", seed)):
            if value is None:
                continue
            if value < 1:
                raise InvalidOptionError(f'The option "{option}" takes a whole number above zero, not {value}.')
            arguments += [option, value]
        if min_piece_size is not None:
            if not 0.001 <= min_piece_size <= 100:
                raise InvalidOptionError(f'The option "--min-piece-size" takes a number of meters from 0.001 to 100, not {min_piece_size}.')
            arguments += ["--min-piece-size", min_piece_size]
        return self.tool.capture(arguments)
