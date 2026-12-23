import functools
import posixpath
import shutil
import xml.etree.ElementTree
from collections.abc import Callable
from pathlib import Path
from typing import ClassVar

from haylen.cmake.engine_tree import EngineTree
from haylen.content.gltf_references import GltfReferences
from haylen.content.model_conversion import ModelConversion
from haylen.content.model_metadata import ModelMetadata
from haylen.content.model_tool import ModelTool
from haylen.core.errors.build_error import BuildError
from haylen.core.errors.haylen_error import HaylenError
from haylen.core.folders import Folders
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.engine.desktop_gpu_tests import DesktopGpuTests
from haylen.engine.gltf_page import GltfPage
from haylen.engine.gltf_samples import GltfSamples
from haylen.engine.gltf_validator import GltfValidator
from haylen.toolchains.blender import Blender


class GltfTests:
    """The proof of the support of glTF 2.0 on this machine. A test program loads and draws every file of the official sample models on each graphics API that starts here and compares the images of the APIs, the official validator checks what the engine exports, what the model tool prepares and what the import through Blender writes, and a local page shows the images beside the official ones."""

    TARGET = "haylen-gltf-tests"
    # The variable through which the test program takes the app folder of the samples.
    SAMPLES_VARIABLE = "HAYLEN_GLTF_SAMPLES"
    RESULTS_VARIABLE = "GTEST_OUTPUT"
    OUTPUT = "gltf-test-output"
    # Every step of the model tool that changes the meshes of a model and that the validator can read back, which the compression of meshes and the encoding of images are not.
    PROFILE: ClassVar[dict[str, object]] = {"weld": True, "optimize": True, "quantize": True, "tangents": True, "levels": [0.5, 0.25]}
    # A skinned and animated model, which goes through Blender into each format that Haylen exports and back.
    ROUND_TRIP = "Models/RiggedFigure/glTF-Binary/RiggedFigure.glb"

    def __init__(self, context: ToolingContext) -> None:
        self.context = context
        self.problems: list[str] = []

    def run(self, configuration: str, api: str | None) -> dict[str, object]:
        validator = GltfValidator.download(self.context)
        samples = GltfSamples.download(self.context)
        tree = EngineTree(self.context, EngineTree.host_name(configuration))
        tree.ensure(tree.command(configuration, *EngineTree.host_options()))
        tree.build([GltfTests.TARGET, ModelTool.TOOL.name], configuration)

        output = tree.folder / GltfTests.OUTPUT
        Folders.remove(output)
        output.mkdir(parents=True)
        self.draw(tree, samples, output, api)
        self.prepare(ModelTool(self.context, tree.binary(ModelTool.TOOL.name)), samples, output / "prepared")
        converted = self.convert(samples, output)
        self.context.terminal.step("Checking the written models with the official validator of glTF")
        for name in ("exported", "prepared", "converted"):
            self.problems += validator.check(output / name, output / "validator.yaml")

        page = GltfPage(samples, output)
        shown = Repository.shown(page.write(self.problems))
        self.context.terminal.info(f"The images of the models stand beside the official ones in `{shown}`.")
        if self.problems:
            raise BuildError(f"The proof of glTF failed for the reasons below, which `{shown}` lists too.", details="\n".join(self.problems))
        apis = page.apis()
        if len(apis) == 1:
            self.context.terminal.warning(f'Only "{apis[0]}" drew the models, so no image was compared with the one of another graphics API.')
        self.context.terminal.success("The proof of glTF passed.")
        return {"tree": str(tree.folder), "graphicsApis": apis, "convertedThroughBlender": converted, "page": str(page.file)}

    def draw(self, tree: EngineTree, samples: GltfSamples, output: Path, api: str | None) -> None:
        """Runs the test program, whose output the developer reads, and keeps a problem for each test that failed."""
        results = output / "results.xml"
        env = {**self.context.environment, GltfTests.SAMPLES_VARIABLE: str(samples.folder), GltfTests.RESULTS_VARIABLE: f"xml:{results}"}
        if api:
            env[DesktopGpuTests.API_VARIABLE] = api
        self.context.terminal.step(f'Loading and drawing the sample models of glTF on "{api}"' if api else "Loading and drawing the sample models of glTF on every graphics API of the build")
        status = self.context.process.stream([tree.binary(GltfTests.TARGET)], cwd=Repository.ENGINE / "tests", env=env)
        failed = GltfTests.failed(results)
        self.problems += [f'The test "{name}" failed, as the output of the tests above explains.' for name in failed]
        if status != 0 and not failed:
            self.problems.append("The test program stopped before it ran every test, as its output above explains.")

    @staticmethod
    def failed(results: Path) -> list[str]:
        """The names of the tests that failed, from the results that the program writes once it ran every test."""
        if not results.is_file():
            return []
        cases = xml.etree.ElementTree.parse(results).iter("testcase")
        return [case.get("name", "") for case in cases if case.find("failure") is not None]

    def prepare(self, tool: ModelTool, samples: GltfSamples, output: Path) -> None:
        """Prepares the first file of each model with the model tool, besides those that the engine refuses, with the images that it names beside it, as the package of an app holds them."""
        self.context.terminal.step("Preparing the sample models of glTF with the model tool")
        for model in samples.models():
            file = model.files[0]
            if samples.is_refused(file):
                continue
            target = output / posixpath.dirname(file) / "model.glb"
            target.parent.mkdir(parents=True)
            self.attempt(functools.partial(GltfTests.prepare_model, tool, samples, file, target, output))

    @staticmethod
    def prepare_model(tool: ModelTool, samples: GltfSamples, file: str, target: Path, output: Path) -> None:
        tool.prepare(samples.folder, file, target, GltfTests.PROFILE)
        for image in GltfReferences.paths(GltfReferences.read(target), file, "images"):
            place = output / image
            place.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(samples.content / image, place)

    def convert(self, samples: GltfSamples, output: Path) -> bool:
        """Converts the samples of the archived extension through Blender, and a model into each format that Haylen exports and back, and tells whether this machine has the Blender that does it."""
        problem = Blender.status(self.context.process, self.context.environment).problem
        if problem is not None:
            self.context.terminal.warning(f"The conversions through Blender were not checked. {problem}")
            return False

        self.context.terminal.step("Converting models of glTF through Blender")
        conversion = ModelConversion(self.context)
        converted = output / "converted"
        formats = output / "formats"
        converted.mkdir()
        formats.mkdir()
        for file in (file for model in samples.models() for file in model.files if samples.is_archived(file)):
            target = converted / f"{posixpath.dirname(file).replace('/', '-')}.glb"
            self.attempt(functools.partial(conversion.convert, samples.content / file, target, 1.0, ModelMetadata(path=file)))
        for name in ModelConversion.EXPORTED:
            self.attempt(functools.partial(GltfTests.round_trip, conversion, samples, name, formats, converted))
        return True

    @staticmethod
    def round_trip(conversion: ModelConversion, samples: GltfSamples, name: str, formats: Path, converted: Path) -> None:
        source = samples.content / GltfTests.ROUND_TRIP
        exported = conversion.export_model(source, name, formats / f"{source.stem}.{name}", 1.0)
        conversion.convert(exported, converted / f"{source.stem}-{name}.glb", 1.0, ModelMetadata(path=exported.name))

    def attempt(self, action: Callable[[], object]) -> None:
        """Runs a step on one model and keeps its failure as a problem, so the proof goes on with the other models."""
        try:
            action()
        except HaylenError as error:
            self.problems.append(error.message)
