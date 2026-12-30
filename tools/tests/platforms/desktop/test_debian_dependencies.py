from pathlib import Path

import pytest

from haylen.platforms.desktop.debian_dependencies import DebianDependencies
from tests.support.native_binaries import NativeBinaries


class DebianDependenciesTest:
    """A `.deb` installs on every distribution that the app starts on, since it asks for the C library of the app and for the other libraries by their names alone, and never for the versions of the machine that packed it."""

    @pytest.mark.parametrize(
        ("linked", "required", "brought", "depends"),
        [
            (("libX11.so.6", "libXrandr.so.2", "libc.so.6", "libm.so.6", "ld-linux-x86-64.so.2"), (), (), "libc6 (>= 2.28), libx11-6, libxrandr2"),
            ((), (), (), "libc6 (>= 2.28)"),
            (("libgobject-2.0.so.0", "libglib-2.0.so.0", "libgcc_s.so.1"), (), (), "libc6 (>= 2.28), libgcc-s1 | libgcc1, libglib2.0-0"),
            (("libdbus-1.so.3", "libmaps.so", "libvendor.so.2"), ("libvendor2 | libvendor1", "libdbus-1-3"), ("libvendor.so.2",), "libc6 (>= 2.28), libdbus-1-3, libvendor2 | libvendor1"),
        ],
    )
    def test_the_packages_come_from_the_files_that_the_app_links_and_from_its_plugins(self, tmp_path: Path, linked: tuple[str, ...], required: tuple[str, ...], brought: tuple[str, ...], depends: str):
        libraries = tmp_path / "lib"
        libraries.mkdir()
        (tmp_path / "island").write_bytes(NativeBinaries.elf([], libraries=linked))
        (libraries / "libmaps.so").write_bytes(NativeBinaries.elf([], libraries=("libc.so.6",)))
        (tmp_path / "notes.txt").write_text("Notes", encoding="utf-8")

        assert DebianDependencies.find(tmp_path, "2.28", required, brought) == depends
