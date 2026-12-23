from collections.abc import Sequence
from pathlib import Path

from haylen.core.errors.build_error import BuildError
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.extensions.backend_registry import BackendRegistry
from haylen.sdk.host_tools import HostTools


class ModelTool:
    """The model tool `haylen-model`, a host tool of the desktop SDK that prepares the models and textures of apps with the format library of the engine: it encodes images into KTX2 textures, prepares the meshes of glTF files and bakes the convex hulls of the colliders and the pieces of the breakable nodes of glTF files. The tooling finds it in an installed SDK of this machine that was built from the engine sources of this checkout, which the app commands that build build first through the engine port whose SDK carries it when no installed SDK holds it."""

    TOOL = HostTools.Tool(name="haylen-model", title="model tool", purpose="which prepares the models and textures of apps")
    # The bound of the conversion of one OpenEXR image, which reads, halves and compresses an image of up to 16384 pixels on a side.
    TEXTURE_SECONDS = 600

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

    def texture(self, image: Path, texture: Path) -> None:
        """Converts an OpenEXR image into the KTX2 texture of the half floats of its light with its mip levels, or fails with the sentence of the tool, which names the image and what to change."""
        answer = self.context.process.attempt(
            [self.executable, "texture", "--input", image.resolve(), "--output", texture.resolve(), "--format", "none", "--mipmaps"], seconds=ModelTool.TEXTURE_SECONDS
        )
        if answer.code != 0:
            said = (answer.error_text or answer.text).strip().removeprefix("Error: ")
            raise BuildError(said or f"The OpenEXR image `{Repository.shown(image)}` does not convert into a texture, and the model tool said nothing.")
