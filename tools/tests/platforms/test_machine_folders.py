from pathlib import Path

from haylen.core.repository import Repository
from haylen.platforms.machine_folders import MachineFolders
from haylen.platforms.verification_check import VerificationCheck


class MachineFoldersTest:
    """The verification of a Release build reads the shipped binary and its symbols for every folder of the machine that built them, which the maps of the compiles name by fixed names."""

    def test_a_binary_that_names_a_folder_of_the_machine_fails(self, tmp_path: Path):
        app = tmp_path / "apps" / "sky"
        binary = tmp_path / "sky"
        symbols = tmp_path / "sky.debug"
        binary.write_bytes(b"\x7fELF\x00engine/src/core/Engine.cpp\x00")
        symbols.write_bytes(b"\x00" + str(app / "src" / "App.cpp").encode() + b"\x00")

        check = MachineFolders.verify((binary, symbols), MachineFolders.of(app, tmp_path / "sdk", {}), "desktop")

        assert check.outcome is VerificationCheck.Outcome.FAILED
        assert check.detail.startswith(f"The file `{Repository.shown(symbols)}` names the folder `{app.as_posix()}` of this machine")

    def test_symbols_that_name_the_folder_of_the_sdk_fail(self, tmp_path: Path):
        sdk = tmp_path / "build" / "sdk" / "desktop-release"
        symbols = tmp_path / "sky.debug"
        symbols.write_bytes(b"\x00" + str(sdk / "linux-x86_64" / "include" / "haylen" / "core" / "Engine.hpp").encode() + b"\x00sdk/include/haylen/math/Vec2.hpp\x00")

        check = MachineFolders.verify((symbols,), MachineFolders.of(tmp_path / "app", sdk, {}), "desktop")

        assert check.outcome is VerificationCheck.Outcome.FAILED
        assert f"names the folder `{sdk.as_posix()}` of this machine" in check.detail

    def test_mapped_names_and_folders_of_other_machines_pass(self, tmp_path: Path):
        binary = tmp_path / "sky"
        binary.write_bytes(b"engine/src/core/Engine.cpp\x00app/src/App.cpp\x00sdk/include/haylen/core/Engine.hpp\x00deps/lua/lstrlib.c\x00/usr/include/c++/14/vector\x00")

        check = MachineFolders.verify((binary,), MachineFolders.of(tmp_path / "app", tmp_path / "sdk", {"VARN_PACKAGE_CACHE": str(tmp_path / "packages")}), "desktop")

        assert check.outcome is VerificationCheck.Outcome.PASSED

    def test_every_folder_that_a_build_reads_is_named(self, tmp_path: Path):
        folders = MachineFolders.of(tmp_path / "app", tmp_path / "sdk", {"CPM_SOURCE_CACHE": str(tmp_path / "cpm"), "VARN_PACKAGE_CACHE": str(tmp_path / "packages")})
        assert folders == (Repository.ROOT, tmp_path / "app", tmp_path / "sdk", tmp_path / "cpm", tmp_path / "packages")
