import shutil
from types import SimpleNamespace

from haylen.cmake.cmake_tree import CMakeTree
from haylen.cmake.shader_stages import ShaderStages
from tests.support.recorded_commands import RecordedCommands


class ShaderStagesTest:
    """The engine keeps its compiled stages in a folder that holds every package of 3D, where the disk has the room, and the shaders of apps keep theirs apart."""

    def test_the_first_configure_takes_the_size_that_the_free_disk_allows(self, tmp_path, monkeypatch):
        recorded = RecordedCommands(tmp_path, {"CPM_SOURCE_CACHE": str(tmp_path / "cpm")})
        folder = f"-DHAYLEN_SHADER_STAGES_DIR={(tmp_path / 'cpm' / 'haylen-shader-stages').as_posix()}"
        for free, size, said in ((130, "13", "take up to 13 GiB"), (129, "", "more than a tenth of the 129 GiB")):
            monkeypatch.setattr(shutil, "disk_usage", lambda path, free=free: SimpleNamespace(free=free << 30))
            tree = CMakeTree(recorded.context, tmp_path / f"tree-{free}")
            assert ShaderStages.engine_options(tree) == [folder, f"-DHAYLEN_SHADER_STAGES_SIZE={size}"]
            assert said in " ".join(recorded.output.getvalue().split())

            # A tree that decided keeps its size, whatever the disk holds later.
            tree.folder.mkdir()
            (tree.folder / "CMakeCache.txt").write_text(f"HAYLEN_SHADER_STAGES_SIZE:STRING={size}\n", encoding="utf-8")
            assert ShaderStages.engine_options(tree) == []

    def test_a_machine_that_names_the_size_takes_it_whatever_is_free(self, tmp_path, monkeypatch):
        recorded = RecordedCommands(tmp_path, {"CPM_SOURCE_CACHE": str(tmp_path / "cpm"), "HAYLEN_SHADER_STAGES_SIZE": "13"})
        monkeypatch.setattr(shutil, "disk_usage", lambda path: SimpleNamespace(free=20 << 30))
        assert "-DHAYLEN_SHADER_STAGES_SIZE=13" in ShaderStages.engine_options(CMakeTree(recorded.context, tmp_path / "tree"))

    def test_apps_never_share_the_folder_of_the_engine(self, tmp_path):
        recorded = RecordedCommands(tmp_path, {"CPM_SOURCE_CACHE": str(tmp_path)})
        assert ShaderStages.app_arguments(recorded.context) == ["--cache", str(tmp_path / "haylen-app-shader-stages"), "--cache-size", "2"]
