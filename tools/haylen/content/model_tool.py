from collections.abc import Mapping, Sequence
from pathlib import Path
from typing import ClassVar

from haylen.core.errors.build_error import BuildError
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.extensions.backend_registry import BackendRegistry
from haylen.sdk.host_tools import HostTools


class ModelTool:
    """The model tool `haylen-model`, a host tool of the desktop SDK that prepares the models and textures of apps with the format library of the engine: it encodes images into KTX2 textures, prepares the meshes of glTF files and bakes the convex hulls of the colliders and the pieces of the breakable nodes of glTF files. The tooling finds it in an installed SDK of this machine that was built from the engine sources of this checkout, which the app commands that build build first through the engine port whose SDK carries it when no installed SDK holds it."""

    TOOL = HostTools.Tool(name="haylen-model", title="model tool", purpose="which prepares the models and textures of apps")
    # The bound of the encoding of one image, which reads, halves and encodes an image of up to 16384 pixels on a side.
    TEXTURE_SECONDS = 1800
    # The option of the command `texture` for each key of a texture profile of `haylen.json` that takes a value, and for each one that is on or off.
    TEXTURE_VALUES: ClassVar[dict[str, str]] = {"quality": "--quality", "maxSize": "--max-size", "colorSpace": "--color-space"}
    TEXTURE_FLAGS: ClassVar[dict[str, str]] = {"mipmaps": "--mipmaps", "normalMap": "--normal-map"}

    def __init__(self, context: ToolingContext, executable: Path) -> None:
        self.context = context
        self.executable = executable

    @staticmethod
    def locate(context: ToolingContext, registry: BackendRegistry) -> ModelTool:
        """Finds the model tool in the installed SDKs, or fails with the command that builds the SDK of this machine, which carries it."""
        return ModelTool(context, HostTools.locate(context, registry, ModelTool.TOOL))

    def capture(self, arguments: Sequence[object]) -> str:
        """Runs a command of the tool whose report the developer reads, such as a bake, and returns it."""
        return self.context.process.capture([self.executable, *arguments])

    def texture(self, image: Path, texture: Path, *, formats: Sequence[str], profile: Mapping[str, object]) -> None:
        """Encodes an image into a KTX2 texture in the first of the formats that holds it, with the options of a texture profile of `haylen.json`, or fails with the sentence of the tool, which names the image and what to change."""
        options = [part for key, option in ModelTool.TEXTURE_VALUES.items() if key in profile for part in (option, str(profile[key]))]
        options += [option for key, option in ModelTool.TEXTURE_FLAGS.items() if profile.get(key)]
        answer = self.context.process.attempt(
            [self.executable, "texture", "--input", image.resolve(), "--output", texture.resolve(), "--formats", ",".join(formats), *options], seconds=ModelTool.TEXTURE_SECONDS
        )
        if answer.code != 0:
            said = (answer.error_text or answer.text).strip().removeprefix("Error: ")
            raise BuildError(said or f"The image `{Repository.shown(image)}` does not convert into a texture, and the model tool said nothing.")
