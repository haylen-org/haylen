from pathlib import Path

import pytest

from haylen.cmake.engine_tree import EngineTree
from haylen.core.host import Host
from haylen.core.repository import Repository
from haylen.engine.desktop_gpu_tests import DesktopGpuTests
from haylen.toolchains.software_adapter import SoftwareAdapter
from tests.support.recorded_commands import RecordedCommands


class DesktopGpuTestsTest:
    """The GPU tests on this machine, whose program never runs."""

    @pytest.mark.parametrize(("system", "software", "takes"), [("windows", "1", True), ("windows", "0", False), ("linux", "1", False)])
    def test_only_the_software_run_of_windows_draws_on_the_pinned_adapter(self, tmp_path, monkeypatch, system, software, takes):
        library = Path("warp/d3d10warp.dll")
        recorded = RecordedCommands(tmp_path, {DesktopGpuTests.SOFTWARE_VARIABLE: software})
        monkeypatch.setattr(Repository, "ENGINE_BUILDS", tmp_path / "trees")
        monkeypatch.setattr(Host, "system", staticmethod(lambda: system))
        monkeypatch.setattr(SoftwareAdapter, "path", staticmethod(lambda context: library))

        DesktopGpuTests(recorded.context).run_program(EngineTree(recorded.context, "tree"), "direct3D12", None)

        assert recorded.options[0]["env"].get(DesktopGpuTests.SOFTWARE_LIBRARY_VARIABLE) == (str(library) if takes else None)
