import json
import struct
from pathlib import Path

import pytest

from haylen.content.model_conversion import ModelConversion
from haylen.core.errors.build_error import BuildError
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.process import Process
from haylen.toolchains.blender import Blender
from tests.support.recorded_commands import RecordedCommands


class ModelConversionTest:
    VERSION = "Blender 4.5.3 LTS\n"

    @staticmethod
    def recorded(folder: Path) -> RecordedCommands:
        program = folder / "blender"
        program.write_text("#!/bin/sh\n", encoding="utf-8")
        return RecordedCommands(folder, {"HAYLEN_BLENDER": str(program)}, answer=lambda command: ModelConversionTest.VERSION)

    @staticmethod
    def app(folder: Path) -> Path:
        app = folder / "app"
        (app / "content").mkdir(parents=True)
        (app / "haylen.json").write_text("{}", encoding="utf-8")
        return app

    @staticmethod
    def glb(path: Path, document: dict[str, object]) -> Path:
        data = json.dumps(document).encode("utf-8")
        data += b" " * (-len(data) % 4)
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(struct.pack("<4sII", b"glTF", 2, 20 + len(data)) + struct.pack("<I4s", len(data), b"JSON") + data)
        return path

    def test_an_fbx_file_goes_through_blender_run_without_a_window_into_the_models_of_the_content(self, tmp_path: Path):
        recorded = ModelConversionTest.recorded(tmp_path)
        app = ModelConversionTest.app(tmp_path)
        source = tmp_path / "art" / "ship.fbx"
        source.parent.mkdir()
        source.write_bytes(b"fbx")

        written = ModelConversion(recorded.context).import_model(app, source, None, 0.01)

        assert written == app / "content" / "models" / "ship.glb"
        program = recorded.context.environment["HAYLEN_BLENDER"]
        script = str(ModelConversion.SCRIPT)
        assert recorded.commands[-1] == [
            program,
            "--background",
            "--factory-startup",
            "--python-exit-code",
            "1",
            "--python",
            script,
            "--",
            "import",
            str(source.resolve()),
            str(written.resolve()),
            "0.01",
        ]

    def test_a_glb_file_that_needs_no_change_is_copied_without_blender(self, tmp_path: Path):
        recorded = ModelConversionTest.recorded(tmp_path)
        app = ModelConversionTest.app(tmp_path)
        source = ModelConversionTest.glb(tmp_path / "ship.glb", {"asset": {"version": "2.0"}})

        written = ModelConversion(recorded.context).import_model(app, source, "vehicles/ship.glb", 1.0)

        assert written.read_bytes() == source.read_bytes()
        assert written == app / "content" / "vehicles" / "ship.glb"
        assert recorded.commands == []

    def test_a_glb_file_with_an_archived_extension_goes_through_blender(self, tmp_path: Path):
        recorded = ModelConversionTest.recorded(tmp_path)
        app = ModelConversionTest.app(tmp_path)
        source = ModelConversionTest.glb(tmp_path / "old.glb", {"asset": {"version": "2.0"}, "extensionsUsed": ["KHR_materials_pbrSpecularGlossiness"]})

        ModelConversion(recorded.context).import_model(app, source, None, 1.0)

        assert recorded.commands[-1][-4:] == ["import", str(source.resolve()), str((app / "content" / "models" / "old.glb").resolve()), "1.0"]

    @pytest.mark.parametrize("output", ["content/models/ship.glb", "../ship.glb", "models/ship.gltf"])
    def test_an_output_outside_the_content_or_of_another_form_is_refused(self, tmp_path: Path, output: str):
        recorded = ModelConversionTest.recorded(tmp_path)
        app = ModelConversionTest.app(tmp_path)
        source = tmp_path / "ship.obj"
        source.write_text("v 0 0 0\n", encoding="utf-8")

        with pytest.raises(InvalidOptionError) as raised:
            ModelConversion(recorded.context).import_model(app, source, output, 1.0)

        assert raised.value.message == f'The output "{output}" is no GLB file of the content of the app. Name one as the engine does, such as "models/ship.glb", without "content/".'

    def test_a_model_that_blender_does_not_convert_fails_with_the_sentence_of_the_script(self, tmp_path: Path):
        recorded = ModelConversionTest.recorded(tmp_path)
        app = ModelConversionTest.app(tmp_path)
        source = tmp_path / "broken.ply"
        source.write_text("ply\n", encoding="utf-8")
        printed = "Read prefs\nError: The file holds no faces.\nBlender quit\n"
        recorded.context.process.attempt = lambda command, **options: Process.Answer(
            0 if "--version" in command else 1, (ModelConversionTest.VERSION if "--version" in command else printed).encode("utf-8"), b""
        )

        with pytest.raises(BuildError) as raised:
            ModelConversion(recorded.context).import_model(app, source, None, 1.0)

        assert (raised.value.message, raised.value.details) == ("The file holds no faces.", printed)

    def test_an_export_writes_the_format_of_its_output_and_refuses_another_suffix(self, tmp_path: Path):
        recorded = ModelConversionTest.recorded(tmp_path)
        source = ModelConversionTest.glb(tmp_path / "ship.glb", {"asset": {"version": "2.0"}})
        output = tmp_path / "exports" / "ship.usdz"

        ModelConversion(recorded.context).export_model(source, "usdz", output)
        with pytest.raises(InvalidOptionError) as raised:
            ModelConversion(recorded.context).export_model(source, "stl", output)

        assert recorded.commands[-1][-3:] == ["export", str(source.resolve()), str(output.resolve())]
        assert raised.value.message.endswith('does not end with ".stl". Name a file of the format.')

    def test_the_script_of_blender_asks_for_the_same_blender_as_the_tooling(self):
        script = ModelConversion.SCRIPT.read_text(encoding="utf-8")

        assert f"MINIMUM = {Blender.MINIMUM}" in script
