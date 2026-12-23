import functools
import json
from pathlib import Path

import pytest

from haylen.cmake.engine_tree import EngineTree
from haylen.content.model_tool import ModelTool
from haylen.core.errors.build_error import BuildError
from haylen.core.process import Process
from haylen.core.repository import Repository
from haylen.engine.gltf_samples import GltfSamples
from haylen.engine.gltf_tests import GltfTests
from haylen.engine.gltf_validator import GltfValidator
from haylen.toolchains.blender import Blender
from tests.support.recorded_commands import RecordedCommands


class GltfTestsTest:
    """The proof of glTF with two models of the tests in place of the official samples: it goes on after the failure of one model, and ends with every problem of the tests, the model tool and the validator, which its page lists too."""

    @staticmethod
    def write_samples(folder: Path) -> GltfSamples:
        samples = GltfSamples(folder)
        for name in ("Cube", "Rose"):
            file = samples.content / "Models" / name / "glTF" / f"{name}.gltf"
            file.parent.mkdir(parents=True)
            file.write_text('{"asset": {"version": "2.0"}}', encoding="utf-8")
        entries = [{"name": name, "label": f"The {name}", "screenshot": "screenshot/screenshot.png", "variants": {}} for name in ("Rose", "Cube")]
        samples.index.write_text(json.dumps(entries), encoding="utf-8")
        return samples

    @staticmethod
    def play(problem: bool, command: list[object], *, cwd: Path, env: dict[str, str]) -> int:
        """The test program of the tests, which draws the cube on one graphics API and writes its results."""
        results = Path(env["GTEST_OUTPUT"].removeprefix("xml:"))
        capture = results.parent / "captures" / "Models" / "Cube" / "glTF" / "vulkan.png"
        capture.parent.mkdir(parents=True)
        capture.write_bytes(b"image")
        failure = "<failure/>" if problem else ""
        results.write_text(f'<testsuites><testsuite><testcase name="Draws/Cube_glTF">{failure}</testcase><testcase name="Draws/Rose_glTF"/></testsuite></testsuites>', encoding="utf-8")
        return 1 if problem else 0

    @staticmethod
    def prepare(problem: bool, app: Path, model: str, output: Path, profile: dict[str, object]) -> None:
        if problem and "Cube" in model:
            raise BuildError("The model tool refuses the cube.")
        output.write_bytes(b"model")

    @staticmethod
    def validate(problem: bool, command: list[object], *, seconds: float) -> Process.Answer:
        """The validator of the tests, which finds an error in the rose after a warning."""
        messages = [{"code": "UNUSED", "message": "Nothing uses it.", "severity": 1}, {"code": "WRONG_TYPE", "message": "The type is wrong.", "severity": 0, "pointer": "/meshes/0"}]
        for file in Path(command[-1]).rglob("*.glb"):
            wrong = problem and "Rose" in file.parts
            issues = {"numErrors": 1 if wrong else 0, "messages": messages if wrong else messages[:1]}
            file.with_name(file.name + ".report.json").write_text(json.dumps({"issues": issues}), encoding="utf-8")
        return Process.Answer(1 if problem else 0, b"", b"")

    @staticmethod
    def make(tmp_path: Path, monkeypatch: pytest.MonkeyPatch, problem: bool) -> GltfTests:
        recorded = RecordedCommands(tmp_path)
        recorded.context.process.stream = functools.partial(GltfTestsTest.play, problem)
        recorded.context.process.attempt = functools.partial(GltfTestsTest.validate, problem)
        samples = GltfTestsTest.write_samples(tmp_path / "samples")
        monkeypatch.setattr(Repository, "ENGINE_BUILDS", tmp_path / "trees")
        monkeypatch.setattr(EngineTree, "command", lambda *arguments: [])
        monkeypatch.setattr(EngineTree, "ensure", lambda *arguments: None)
        monkeypatch.setattr(EngineTree, "host_options", staticmethod(list))
        monkeypatch.setattr(Blender, "find", staticmethod(lambda environment: None))
        monkeypatch.setattr(GltfSamples, "download", staticmethod(lambda context: samples))
        monkeypatch.setattr(GltfValidator, "download", staticmethod(lambda context: GltfValidator(context, Path("gltf_validator"))))
        monkeypatch.setattr(ModelTool, "prepare", lambda self, *arguments: GltfTestsTest.prepare(problem, *arguments))
        return GltfTests(recorded.context)

    def test_a_failure_of_one_model_never_hides_the_problems_of_the_others(self, tmp_path, monkeypatch):
        proof = GltfTestsTest.make(tmp_path, monkeypatch, True)
        with pytest.raises(BuildError) as raised:
            proof.run("Release", None)

        problems = raised.value.details.splitlines()
        assert len(problems) == 3
        assert 'The test "Draws/Cube_glTF" failed' in problems[0]
        assert problems[1] == "The model tool refuses the cube."
        assert '"WRONG_TYPE" at "/meshes/0": The type is wrong.' in problems[2] and "Rose" in problems[2]
        page = next(tmp_path.rglob("index.html")).read_text(encoding="utf-8")
        assert "The model tool refuses the cube." in page
        assert page.index("The Cube") < page.index("captures/Models/Cube/glTF/vulkan.png") < page.index("The Rose")

    def test_a_proof_that_passes_says_what_this_machine_left_unchecked(self, tmp_path, monkeypatch):
        proof = GltfTestsTest.make(tmp_path, monkeypatch, False)
        result = proof.run("Release", None)

        assert result["graphicsApis"] == ["vulkan"] and result["convertedThroughBlender"] is False
        printed = proof.context.terminal.stdout.getvalue()
        assert "The conversions through Blender were not checked." in printed
        assert 'Only "vulkan" drew the models' in printed
