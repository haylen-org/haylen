from pathlib import Path, PurePosixPath

from haylen.content.gltf_references import GltfReferences
from haylen.content.model_tool import ModelTool
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.file_suffix import FileSuffix
from haylen.core.repository import Repository
from haylen.model.model_formats import ModelFormats


class CollisionBake:
    """Bakes the convex hulls of the colliders of a glTF file of an app with the model tool of the desktop SDK, which splits the triangle mesh of each collider of a body that moves into convex hulls with V-HACD and writes them into the file through the extension `KHR_physics_rigid_bodies`, so the physics of the file loads in a world."""

    def __init__(self, tool: ModelTool) -> None:
        self.tool = tool

    @staticmethod
    def check_model(app: Path, model: str) -> str:
        """Returns the path of the model in the content of the app as the engine names it, or fails with what to change."""
        path = PurePosixPath(model)
        if path.is_absolute() or ".." in path.parts or path.parts[:1] == ("content",):
            raise InvalidOptionError(f'The model "{model}" is no path in the content of the app. Name it as the engine does, such as "models/robot.glb", without "content/".')
        if not ModelFormats.is_gltf(model):
            raise InvalidOptionError(f'The model "{model}" is no glTF file. Name a ".glb" or ".gltf" file.')
        file = app / "content" / Path(*path.parts)
        if not file.is_file():
            raise InvalidOptionError(f"The app has no model `{Repository.shown(file)}`. Name a glTF file of its content.")
        return path.as_posix()

    @staticmethod
    def check_output(app: Path, source: str, output: str) -> str:
        """Returns the path of the file of the content that takes the result of a bake, which has the form of the model and lies beside it when the model names other files, or fails with what to change."""
        path = PurePosixPath(source)
        target = PurePosixPath(output)
        if target.is_absolute() or ".." in target.parts or target.parts[:1] == ("content",) or FileSuffix.of(target) != FileSuffix.of(path):
            raise InvalidOptionError(f'The output "{output}" is no file of the content of the app of the form of the model. Name one such as "{path.with_stem(path.stem + "-baked")}".')
        if target.parent != path.parent:
            named = GltfReferences.files(GltfReferences.read(app / "content" / Path(*path.parts)), source)
            if named:
                raise InvalidOptionError(
                    f'The output "{output}" lies in another folder than the model, which names files beside it, such as "{named[0]}". Name an output in the folder of the model, such as "{path.with_stem(path.stem + "-baked")}".'
                )
        return target.as_posix()

    def bake(self, app: Path, model: str, output: str | None, max_hulls: int | None, resolution: int | None, max_vertices: int | None) -> str:
        """Bakes the model, into `output` of the content when it is given, and returns the report of the tool."""
        source = CollisionBake.check_model(app, model)
        arguments: list[object] = ["collision", "--app", app, "--model", source]
        if output is not None:
            arguments += ["--output", CollisionBake.check_output(app, source, output)]
        for option, value in (("--max-hulls", max_hulls), ("--resolution", resolution), ("--max-vertices", max_vertices)):
            if value is None:
                continue
            if value < 1:
                raise InvalidOptionError(f'The option "{option}" takes a whole number above zero, not {value}.')
            arguments += [option, value]
        return self.tool.capture(arguments)
