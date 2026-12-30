from pathlib import Path

import pytest

from haylen.platforms.desktop.debian_dependencies import DebianDependencies
from tests.support.native_binaries import NativeBinaries
from tests.support.recorded_commands import RecordedCommands


class DebianDependenciesTest:
    """A `.deb` installs on every distribution that the app starts on, since the C library that it asks for is the oldest one of the app and never the one of the machine that packed it."""

    @pytest.mark.parametrize(
        ("answer", "required", "depends"),
        [
            ("shlibs:Depends=libx11-6, libxrandr2 (>= 2:1.5.0)\n", (), "libc6 (>= 2.28), libx11-6, libxrandr2 (>= 2:1.5.0)"),
            ("shlibs:Depends=\n", (), "libc6 (>= 2.28)"),
            ("", ("libvendor2 | libvendor1",), "libc6 (>= 2.28), libvendor2 | libvendor1"),
        ],
    )
    def test_the_c_library_comes_from_the_app_and_the_other_packages_from_its_files_and_its_plugins(self, tmp_path: Path, answer: str, required: tuple[str, ...], depends: str):
        app = tmp_path / "products"
        libraries = app / "lib" / "island" / "lib"
        libraries.mkdir(parents=True)
        executable = app / "lib" / "island" / "island"
        executable.write_bytes(NativeBinaries.elf([]))
        (libraries / "libmaps.so").write_bytes(NativeBinaries.elf([]))
        (app / "lib" / "island" / "notes.txt").write_text("Notes", encoding="utf-8")

        recorded = RecordedCommands(tmp_path, answer=lambda command: answer)
        scratch = tmp_path / "dependencies"
        assert DebianDependencies.find(recorded.context, app, libraries, "2.28", required, scratch) == depends
        assert recorded.commands == [["dpkg-shlibdeps", "-O", "--ignore-missing-info", "-xlibc6", f"-l{libraries}", f"-e{executable}", f"-e{libraries / 'libmaps.so'}"]]
        assert recorded.options == [{"cwd": scratch}]
        assert (scratch / "debian" / "control").is_file()
