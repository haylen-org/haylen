import functools
import sys
from collections.abc import Sequence
from pathlib import Path

import pytest

from haylen.content.model_conversion import ModelConversion
from haylen.content.model_metadata import ModelMetadata
from haylen.core.errors.build_error import BuildError
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.process import Process
from haylen.toolchains.blender import Blender
from tests.support.fake_blender import FakeBlender
from tests.support.recorded_commands import RecordedCommands


@pytest.mark.skipif(sys.platform == "win32", reason="The Blender of the test is a script with a shebang.")
class ModelConversionTest:
    VERSION = "Blender 4.5.3 LTS\n"
    METADATA = ModelMetadata(path="ship.fbx")

    @staticmethod
    def recorded(folder: Path) -> RecordedCommands:
        """A context whose Blender runs, while the commands that it takes are recorded."""
        recorded = RecordedCommands(folder, {"HAYLEN_BLENDER": str(FakeBlender(folder).path)})
        recorded.context.process.attempt = functools.partial(ModelConversionTest.attempt, recorded, Process(recorded.context.terminal, recorded.context.clock))
        return recorded

    @staticmethod
    def attempt(recorded: RecordedCommands, native: Process, command: Sequence[object], **options: object) -> Process.Answer:
        recorded.commands.append([str(part) for part in command])
        return native.attempt(command, **options)

    @staticmethod
    def app(folder: Path) -> Path:
        app = folder / "app"
        (app / "content").mkdir(parents=True)
        (app / "haylen.json").write_text("{}", encoding="utf-8")
        return app

    @staticmethod
    def file(folder: Path, name: str, text: str = "model") -> Path:
        source = folder / "art" / name
        source.parent.mkdir(exist_ok=True)
        source.write_text(text, encoding="utf-8")
        return source

    def test_an_fbx_file_goes_through_blender_run_without_a_window_into_the_models_of_the_content(self, tmp_path: Path):
        recorded = ModelConversionTest.recorded(tmp_path)
        app = ModelConversionTest.app(tmp_path)
        source = ModelConversionTest.file(tmp_path, "ship.fbx")
        metadata = ModelMetadata(path="ship.fbx", source="https://example.com/ship", license="CC-BY-4.0", author="Ana")

        written = ModelConversion(recorded.context).import_model(app, source, None, 0.01, metadata)

        assert written == app / "content" / "models" / "ship.glb"
        program = recorded.context.environment["HAYLEN_BLENDER"]
        script = str(ModelConversion.SCRIPT)
        command = recorded.commands[-1]
        assert command[:10] == [program, "--background", "--factory-startup", "--disable-autoexec", "--python-exit-code", "1", "--python", script, "--", "import"]
        assert (command[10], command[12]) == (str(source.resolve()), "0.01")
        assert [path.name for path in written.parent.iterdir()] == ["ship.glb"]
        document = FakeBlender.document(written)
        assert document["extensionsUsed"] == ["KHR_xmp_json_ld"]
        packet = document["extensions"]["KHR_xmp_json_ld"]["packets"][document["asset"]["extensions"]["KHR_xmp_json_ld"]["packet"]]
        assert packet == {
            "@context": {"dc": "http://purl.org/dc/elements/1.1/", "rdf": "http://www.w3.org/1999/02/22-rdf-syntax-ns#"},
            "dc:source": "https://example.com/ship",
            "dc:rights": {"@type": "rdf:Alt", "rdf:_1": {"@language": "x-default", "@value": "CC-BY-4.0"}},
            "dc:creator": {"@list": ["Ana"]},
        }

    def test_a_glb_file_that_needs_no_change_is_copied_without_blender_and_takes_the_terms_that_the_person_names(self, tmp_path: Path):
        recorded = ModelConversionTest.recorded(tmp_path)
        app = ModelConversionTest.app(tmp_path)
        packets = {"KHR_xmp_json_ld": {"packets": [{"@context": {}, "dc:title": "Mast"}, {"@context": {}, "dc:title": "Ship", "dc:source": "harbor"}]}}
        named = {"asset": {"version": "2.0", "extensions": {"KHR_xmp_json_ld": {"packet": 1}}}, "extensions": packets, "extensionsUsed": ["KHR_xmp_json_ld"]}
        source = FakeBlender.glb(tmp_path / "ship.glb", named, b"\x04\x00\x00\x00BIN\x00data")

        written = ModelConversion(recorded.context).import_model(app, source, "vehicles/ship.glb", 1.0, ModelConversionTest.METADATA)
        assert written.read_bytes() == source.read_bytes()
        assert written == app / "content" / "vehicles" / "ship.glb"

        ModelConversion(recorded.context).import_model(app, source, "vehicles/ship.glb", 1.0, ModelMetadata(path="ship.glb", license="CC0"))
        assert written.read_bytes().endswith(b"BIN\x00data")
        packets = FakeBlender.document(written)["extensions"]["KHR_xmp_json_ld"]["packets"]
        assert packets[0] == {"@context": {}, "dc:title": "Mast"}
        assert (packets[1]["dc:title"], packets[1]["dc:source"], packets[1]["dc:rights"]["rdf:_1"]["@value"]) == ("Ship", "harbor", "CC0")
        assert recorded.commands == []

    def test_a_glb_file_with_an_archived_extension_goes_through_blender(self, tmp_path: Path):
        recorded = ModelConversionTest.recorded(tmp_path)
        app = ModelConversionTest.app(tmp_path)
        source = FakeBlender.glb(tmp_path / "old.glb", {"asset": {"version": "2.0"}, "extensionsUsed": ["KHR_materials_pbrSpecularGlossiness"]})

        written = ModelConversion(recorded.context).import_model(app, source, None, 1.0, ModelConversionTest.METADATA)

        assert written == app / "content" / "models" / "old.glb"
        assert recorded.commands[-1][9:11] == ["import", str(source.resolve())]

    @pytest.mark.parametrize("output", ["content/models/ship.glb", "../ship.glb", "models/ship.gltf"])
    def test_an_output_outside_the_content_or_of_another_form_is_refused(self, tmp_path: Path, output: str):
        recorded = ModelConversionTest.recorded(tmp_path)
        app = ModelConversionTest.app(tmp_path)
        source = ModelConversionTest.file(tmp_path, "ship.obj")

        with pytest.raises(InvalidOptionError) as raised:
            ModelConversion(recorded.context).import_model(app, source, output, 1.0, ModelConversionTest.METADATA)

        assert raised.value.message == f'The output "{output}" is no GLB file of the content of the app. Name one as the engine does, such as "models/ship.glb", without "content/".'

    def test_a_model_of_the_content_and_a_file_that_is_no_model_are_refused(self, tmp_path: Path):
        recorded = ModelConversionTest.recorded(tmp_path)
        app = ModelConversionTest.app(tmp_path)
        inside = app / "content" / "ship.fbx"
        inside.write_text("ship", encoding="utf-8")
        conversion = ModelConversion(recorded.context)

        with pytest.raises(InvalidOptionError, match="lies in the content of the app, whose models every build converts already"):
            conversion.import_model(app, inside, None, 1.0, ModelConversionTest.METADATA)
        with pytest.raises(InvalidOptionError, match=r'is of the format "\.svg", which Haylen does not import'):
            conversion.import_model(app, ModelConversionTest.file(tmp_path, "logo.svg"), None, 1.0, ModelConversionTest.METADATA)
        with pytest.raises(InvalidOptionError, match="holds no valid glTF"):
            conversion.import_model(app, ModelConversionTest.file(tmp_path, "ship.glb"), None, 1.0, ModelConversionTest.METADATA)
        with pytest.raises(InvalidOptionError, match='The option "--scale" takes a number above zero'):
            conversion.import_model(app, ModelConversionTest.file(tmp_path, "ship.fbx"), None, 0.0, ModelConversionTest.METADATA)
        assert recorded.commands == []

    def test_a_model_that_blender_does_not_convert_fails_with_the_sentence_of_the_script_and_writes_nothing(self, tmp_path: Path):
        recorded = ModelConversionTest.recorded(tmp_path)
        app = ModelConversionTest.app(tmp_path)
        source = ModelConversionTest.file(tmp_path, "broken.ply", "bad")

        with pytest.raises(BuildError) as raised:
            ModelConversion(recorded.context).import_model(app, source, None, 1.0, ModelConversionTest.METADATA)

        assert raised.value.message == f"The model `{source}` was not converted. Blender says: The file holds no faces."
        assert raised.value.details == "Read prefs\nError: The file holds no faces.\n"
        assert not (app / "content" / "models" / "broken.glb").exists()

    def test_an_export_writes_the_format_of_its_output_and_refuses_another_suffix(self, tmp_path: Path):
        program = tmp_path / "blender"
        program.write_text("#!/bin/sh\n", encoding="utf-8")
        recorded = RecordedCommands(tmp_path, {"HAYLEN_BLENDER": str(program)}, answer=lambda command: ModelConversionTest.VERSION)
        source = FakeBlender.glb(tmp_path / "ship.glb", {"asset": {"version": "2.0"}})
        output = tmp_path / "exports" / "ship.usdz"

        ModelConversion(recorded.context).export_model(source, "usdz", output, 1000.0)
        with pytest.raises(InvalidOptionError) as raised:
            ModelConversion(recorded.context).export_model(source, "stl", output, 1.0)
        with pytest.raises(InvalidOptionError, match='The option "--scale" takes a number above zero, not 0'):
            ModelConversion(recorded.context).export_model(source, "usdz", output, 0.0)

        assert recorded.commands[-1][-4:] == ["export", str(source.resolve()), str(output.resolve()), "1000.0"]
        assert raised.value.message.endswith('does not end with ".stl". Name a file of the format.')

    def test_the_script_of_blender_asks_for_the_same_blender_as_the_tooling(self):
        script = ModelConversion.SCRIPT.read_text(encoding="utf-8")

        assert f"MINIMUM = {Blender.MINIMUM}" in script
