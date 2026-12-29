from collections.abc import Mapping, Sequence
from pathlib import Path
from typing import ClassVar

from haylen.core.child import Child
from haylen.core.errors.build_error import BuildError
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.extensions.backend_registry import BackendRegistry
from haylen.sdk.host_tools import HostTools


class ModelTool:
    """The model tool `haylen-model`, a host tool of the desktop SDK that prepares the models and textures of apps with the format library of the engine: it encodes images into KTX2 textures, draws the pictures of icons, prepares glTF files and bakes the convex hulls of the colliders, the pieces of the breakable nodes and the lightmaps of glTF files. The tooling finds it in an installed SDK of this machine that was built from the engine sources of this checkout, which the app commands that build build first through the engine port whose SDK carries it when no installed SDK holds it."""

    TOOL = HostTools.Tool(name="haylen-model", title="model tool", purpose="which prepares the models and textures of apps")
    # The bound of the encoding of one image, which reads, halves and encodes an image of up to 16384 pixels on a side.
    TEXTURE_SECONDS = 1800
    # The bound of one picture of an icon.
    ICON_SECONDS = 300
    # The start of the lines that tell how far a command came, and the bound of its end once it wrote its last line.
    PROGRESS = "Progress: "
    END_SECONDS = 30
    # The bound of the preparation of one model, which may encode many images.
    MODEL_SECONDS = 7200
    # The option of the command `texture` for each key of a texture profile of `haylen.json` that takes a value, and for each one that is on or off.
    TEXTURE_VALUES: ClassVar[dict[str, str]] = {"quality": "--quality", "maxSize": "--max-size", "colorSpace": "--color-space"}
    TEXTURE_FLAGS: ClassVar[dict[str, str]] = {"mipmaps": "--mipmaps", "normalMap": "--normal-map"}

    # The option of the command `prepare` for each key of a model profile, of its `lightmapUvs`, of its `animation` and of the texture profile of the images inside the model.
    MODEL_FLAGS: ClassVar[dict[str, str]] = {
        "weld": "--weld",
        "optimize": "--optimize",
        "quantize": "--quantize",
        "tangents": "--tangents",
        "lightmapUvs": "--lightmap-uvs",
        "stream": "--stream",
        "proceduralShaders": "--procedural-shaders",
        "automaticLevels": "--automatic-levels",
    }
    LIGHTMAP_VALUES: ClassVar[dict[str, str]] = {"resolution": "--lightmap-resolution", "padding": "--lightmap-padding", "density": "--lightmap-density"}
    ANIMATION_VALUES: ClassVar[dict[str, str]] = {"sampleRate": "--sample-rate", "maxError": "--max-error"}
    ANIMATION_FLAGS: ClassVar[dict[str, str]] = {"quantize": "--quantize-clips"}
    IMAGE_VALUES: ClassVar[dict[str, str]] = {"quality": "--texture-quality", "maxSize": "--texture-max-size"}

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

    def follow(self, arguments: Sequence[object]) -> str:
        """Runs a command of the tool that takes long, shows its latest line in place while it works, and returns its report without the lines of its progress, or fails with the sentence of the tool."""
        terminal = self.context.terminal
        child = self.context.process.spawn([self.executable, *arguments], errors=Child.Errors.PIPED)
        report: list[str] = []
        try:
            for line in child.output:
                terminal.progress(line)
                if not line.startswith(ModelTool.PROGRESS):
                    report.append(line)
            said = child.errors.read().strip().removeprefix("Error: ")
            code = child.wait(ModelTool.END_SECONDS)
        finally:
            terminal.end_progress()
            child.stop(ModelTool.END_SECONDS)
        if code != 0:
            raise BuildError(said or "The model tool stopped before it finished, and it said nothing.")
        return "".join(report)

    def texture(self, image: Path, texture: Path, *, formats: Sequence[str], profile: Mapping[str, object]) -> None:
        """Encodes an image into a KTX2 texture in the first of the formats that holds it, with the options of a texture profile of `haylen.json`, or fails with the sentence of the tool, which names the image and what to change."""
        arguments = ["--formats", ",".join(formats), *ModelTool.values(ModelTool.TEXTURE_VALUES, profile), *ModelTool.flags(ModelTool.TEXTURE_FLAGS, profile)]
        self.write(["texture", "--input", image.resolve(), "--output", texture.resolve(), *arguments], image, ModelTool.TEXTURE_SECONDS)

    def icon(self, output: Path, arguments: Sequence[object], icon: Path) -> None:
        """Draws a picture of the icon of an app with the options of the command `icon`, or fails with the sentence of the tool, which names the picture and what to change."""
        self.write(["icon", "--output", output, *arguments], icon, ModelTool.ICON_SECONDS)

    def prepare(self, app: Path, model: str, output: Path, profile: Mapping[str, object]) -> None:
        """Prepares a glTF file of the content of an app folder, by its asset path, with the options of a model profile of `haylen.json`, whose `textures` holds the options of the texture profile that it names, and shows what the tool kept as it was with the reason and warns of what it left out. It fails with the sentence of the tool, which names the model and what to change."""
        animation = profile.get("animation", {})
        textures = profile.get("textures")
        lightmaps = profile.get("lightmapUvs")
        lightmap_values = ModelTool.values(ModelTool.LIGHTMAP_VALUES, lightmaps) if isinstance(lightmaps, Mapping) else []
        flags = ModelTool.flags(ModelTool.MODEL_FLAGS, {**profile, "lightmapUvs": lightmaps is not None and lightmaps is not False})
        arguments = [*flags, *lightmap_values, "--compress", profile.get("compress", "none")]
        if "octree" in profile:
            arguments += ["--octree-above", str(profile["octree"])]
        if profile.get("levels"):
            arguments += ["--levels", ",".join(str(level) for level in profile["levels"])]
        if animation.get("clips"):
            arguments += ["--clips", ",".join(f"{clip['name']}:{clip['start']}:{clip['end']}" for clip in animation["clips"])]
        if animation.get("tracks"):
            arguments += ["--tracks", ",".join(animation["tracks"])]
        if not animation.get("rootMotion", True):
            arguments.append("--in-place")
        arguments += [*ModelTool.values(ModelTool.ANIMATION_VALUES, animation), *ModelTool.flags(ModelTool.ANIMATION_FLAGS, animation)]
        if textures is not None:
            arguments += ["--texture-formats", ",".join(textures["formats"]), *ModelTool.values(ModelTool.IMAGE_VALUES, textures)]

        report = self.write(["prepare", "--app", app.resolve(), "--model", model, "--output", output.resolve(), *arguments], Path(model), ModelTool.MODEL_SECONDS)
        # A model that nobody asked to prepare says nothing of the meshes that gain no levels of detail.
        asked = profile.keys() != {"automaticLevels"}
        for line in report.splitlines():
            if (line.startswith("Kept ") and asked) or line.startswith("Heavy "):
                self.context.terminal.note(f"In `{model}`: {line}")
            elif line.startswith("Left out "):
                self.context.terminal.warning(f"In `{model}`: {line}")

    def write(self, arguments: Sequence[object], source: Path, seconds: float) -> str:
        """Runs a command of the tool that writes an asset and returns its report, or fails with the sentence of the tool."""
        answer = self.context.process.attempt([self.executable, *arguments], seconds=seconds)
        if answer.code != 0:
            said = (answer.error_text or answer.text).strip().removeprefix("Error: ")
            raise BuildError(said or f"The asset `{Repository.shown(source)}` could not be prepared, and the model tool said nothing.")
        return answer.text

    @staticmethod
    def values(options: Mapping[str, str], profile: Mapping[str, object]) -> list[str]:
        """The options of the keys that a profile gives a value, each with it."""
        return [part for key, option in options.items() if key in profile for part in (option, str(profile[key]))]

    @staticmethod
    def flags(options: Mapping[str, str], profile: Mapping[str, object]) -> list[str]:
        """The options of the keys that a profile turns on."""
        return [option for key, option in options.items() if profile.get(key)]
