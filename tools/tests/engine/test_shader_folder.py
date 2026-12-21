import shutil
import subprocess
from pathlib import Path

import pytest

from haylen.core.repository import Repository


@pytest.mark.skipif(shutil.which("cmake") is None, reason="The module runs through CMake.")
class ShaderFolderTest:
    """The CMake module that keeps exactly the shader packages of the current sources in the folder of the shader packages of a build tree."""

    MODULE = Repository.ENGINE / "cmake" / "haylen-shader-folder.cmake"

    @staticmethod
    def keep(directory: Path, packages: list[Path], script: Path) -> None:
        names = " ".join(f'"{package.as_posix()}"' for package in packages)
        script.write_text(f'include("{ShaderFolderTest.MODULE.as_posix()}")\nhaylen_keep_shader_packages("{directory.as_posix()}" {names})\n', encoding="utf-8")
        subprocess.run(["cmake", "-P", script], check=True, capture_output=True)

    def test_a_package_whose_source_left_goes_and_every_other_file_stays(self, tmp_path):
        folder = tmp_path / "haylen-shaders"
        folder.mkdir()
        mesh = folder / "mesh3d.shader"
        removed = folder / "reveal3d.shader"
        note = folder / "notes.txt"
        for path in (mesh, removed, note):
            path.write_bytes(b"package")

        ShaderFolderTest.keep(folder, [mesh], tmp_path / "keep.cmake")

        assert sorted(path.name for path in folder.iterdir()) == ["mesh3d.shader", "notes.txt"]
