import pytest

from haylen.core.errors.missing_toolchain_error import MissingToolchainError
from haylen.core.host import Host
from haylen.toolchains.llvm import Llvm


class LlvmTest:
    def test_looks_in_every_version_that_the_packages_installed_the_newest_first(self, tmp_path, monkeypatch):
        for name in ("llvm-9", "llvm-23", "llvm-18", "llvm-tools", "python3"):
            (tmp_path / name).mkdir()
        monkeypatch.setattr(Llvm, "VERSIONED_ROOT", tmp_path)

        folders = Llvm.folders(None, {})

        assert folders[len(Llvm.PACKAGE_FOLDERS) :] == [tmp_path / "llvm-23" / "bin", tmp_path / "llvm-18" / "bin", tmp_path / "llvm-9" / "bin"]

    def test_finds_clang_tidy_in_the_named_folder_and_otherwise_on_the_path(self, tmp_path, monkeypatch):
        tool = Host.executable("clang-tidy")
        for name in ("llvm", "path"):
            (tmp_path / name).mkdir()
            (tmp_path / name / tool).touch(mode=0o755)
        monkeypatch.setattr(Llvm, "PACKAGE_FOLDERS", ())
        monkeypatch.setattr(Llvm, "VERSIONED_ROOT", tmp_path / "none")
        monkeypatch.setenv("PATH", str(tmp_path / "path"))

        assert Llvm.clang_tidy(str(tmp_path / "llvm"), {}) == tmp_path / "llvm" / tool
        assert Llvm.clang_tidy(None, {Llvm.VARIABLE: str(tmp_path / "llvm")}) == tmp_path / "llvm" / tool
        assert Llvm.clang_tidy(None, {}) == tmp_path / "path" / tool

        with pytest.raises(MissingToolchainError, match=r'The command "clang-tidy" was not found\.'):
            Llvm.clang_tidy(str(tmp_path), {})
