from pathlib import Path

from haylen.native.elf_static_part import ElfStaticPart
from tests.support.recorded_commands import RecordedCommands


class ElfStaticPartTest:
    """The prebuilt engine part of Android and Linux holds everything that it calls, since the app that links it never sees the CMake project of the plugin."""

    def test_the_object_of_the_part_takes_the_static_libraries_that_the_part_links(self, tmp_path):
        recorded = RecordedCommands(tmp_path)
        recorded.answer = lambda command: "haylen_plugin_camera_kit T 0 0\n"
        part, codec = tmp_path / "out" / "libhaylen-plugin-camera-kit.a", tmp_path / "out" / "libcamera-codec.a"
        part.parent.mkdir()
        for library in (part, codec):
            library.write_bytes(b"!<arch>\n")
        output = tmp_path / "output" / part.name
        output.parent.mkdir()
        output.with_suffix(".o").write_bytes(b"")

        ElfStaticPart(recorded.context.process, Path("ld.lld"), Path("llvm-objcopy"), Path("llvm-ar"), Path("llvm-nm")).localize("static library", part, ("haylen_plugin_camera_kit",), output)

        link = next(command for command in recorded.commands if command[0] == "ld.lld")
        assert link[link.index("--whole-archive") : link.index("-o")] == ["--whole-archive", str(part), "--no-whole-archive", str(codec)]
