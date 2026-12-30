import re
import shutil
import subprocess
from pathlib import Path

import pytest

from haylen.core.repository import Repository


class LicensesTest:
    """The notices of `haylen_license`, which stops the configuration of the engine instead of shipping an app without the license of a library that it carries."""

    CMAKE = Repository.ENGINE / "cmake"
    LICENSES = CMAKE / "haylen-licenses.cmake"
    DEPENDENCIES = CMAKE / "haylen-dependencies.cmake"
    # The name, the address and the rest of the declaration of every library under the MPL.
    MPL = re.compile(r'haylen_license\((\S+) NAME "([^"]+)" SPDX MPL-2\.0 .*?SOURCE "([^"]+)"([^)]*)\)')

    @staticmethod
    def configure(folder: Path, script: str) -> subprocess.CompletedProcess:
        """Runs a script with the functions of the licenses, whose texts lie in the folder `haylen-licenses` of the folder."""
        (folder / "script.cmake").write_text(f'include("{LicensesTest.LICENSES.as_posix()}")\n{script}\n', encoding="utf-8")
        return subprocess.run([shutil.which("cmake"), "-P", "script.cmake"], cwd=folder, capture_output=True, text=True, timeout=60, check=False)

    @staticmethod
    def said(answer: subprocess.CompletedProcess) -> str:
        """The error of the configuration in one line, since CMake breaks its lines."""
        return " ".join(answer.stderr.split())

    @pytest.mark.parametrize(
        ("script", "sentence"),
        [
            ('haylen_license(tiny NAME "Tiny" SPDX MIT FILES "LICENSE")', 'Tiny has no license file "LICENSE". Name the file of its source that holds its license in "haylen_license".'),
            ('haylen_license(tiny NAME "Tiny" SPDX MIT)', 'The license "tiny" lacks its name, its SPDX expression or its file.'),
            ("set(CPM_PACKAGES tiny)\nhaylen_check_licenses()", 'The package "tiny" names no license, so no app could carry its notice.'),
        ],
    )
    def test_a_library_without_a_license_file_stops_the_configuration_with_its_name(self, tmp_path, script, sentence):
        answer = LicensesTest.configure(tmp_path, script)
        assert answer.returncode != 0
        assert sentence in LicensesTest.said(answer)

    def test_the_notice_of_a_library_under_the_mpl_names_its_source_and_the_patches_of_haylen(self, tmp_path):
        """The declarations of the engine themselves, so a library whose source the engine patches never hides it."""
        text = LicensesTest.DEPENDENCIES.read_text(encoding="utf-8")
        declared = LicensesTest.MPL.findall(text)
        assert declared
        for identifier, name, source, rest in declared:
            package = re.search(rf"CPMAddPackage\(\s*NAME {identifier}\b(.*?)\n\s*\)", text, re.DOTALL)[1]
            variable = re.search(r"PATCHES \$\{(\w+)\}", package)
            patches = re.findall(r"patches/([\w.-]+\.patch)", re.search(rf"set\({variable[1]} (.*?)\)", text)[1]) if variable else []
            folder = tmp_path / identifier
            folder.mkdir()
            (folder / "LICENSE").write_text("Mozilla Public License Version 2.0\n", encoding="utf-8")
            values = f'set({variable[1]} "{";".join(f"/engine/{patch}" for patch in patches)}")\n' if variable else ""

            answer = LicensesTest.configure(folder, f'{values}haylen_license({identifier} NAME "{name}" SPDX MPL-2.0 FILES "LICENSE" SOURCE "{source}"{rest})')

            assert answer.returncode == 0, answer.stderr
            notice = (folder / "haylen-licenses" / f"{identifier}.txt").read_text(encoding="utf-8")
            assert notice.startswith(f"{name} comes under the license MPL-2.0. Its source is at {source}.")
            assert "Mozilla Public License Version 2.0" in notice
            assert (f"Haylen builds it with its patches {', '.join(patches)}, which are in the folder engine/cmake/patches" in notice) == bool(patches), identifier
