import re
from pathlib import Path

import pytest

from haylen.core.engine_revision import EngineRevision
from haylen.core.errors.incompatible_sdk_error import IncompatibleSdkError
from haylen.core.host import Host
from haylen.core.repository import Repository
from haylen.engine.consumers import Consumers
from haylen.extensions.backend_registry import BackendRegistry
from haylen.model.configuration import Configuration
from haylen.platforms.apple.apple_backend import AppleBackend
from haylen.platforms.player.player_backend import PlayerBackend
from haylen.sdk.sdk_catalog import SdkCatalog
from haylen.toolchains.linux_toolchain import LinuxToolchain
from haylen.toolchains.shader_compiler import ShaderCompiler
from tests.platforms.apple.apple_fixture import AppleFixture
from tests.platforms.desktop.desktop_fixture import DesktopFixture
from tests.support.recorded_commands import RecordedCommands
from tests.support.tooling_fixture import ToolingFixture


class ConsumersTest:
    def test_the_package_mode_takes_the_desktop_sdk_of_this_mac_and_never_the_apple_sdk(self, tmp_path, monkeypatch):
        monkeypatch.setattr(Host, "system", staticmethod(lambda: "macos"))
        monkeypatch.setattr(Host, "architecture", staticmethod(lambda: "arm64"))
        monkeypatch.setattr(EngineRevision, "read", lambda revision: ToolingFixture.REVISION)
        apple = AppleFixture(tmp_path / "apple", monkeypatch)
        desktop = DesktopFixture(tmp_path / "desktop", monkeypatch)
        registry = BackendRegistry(apple.context, [("apple", lambda: AppleBackend), ("player", lambda: PlayerBackend)], [])
        consumers = Consumers(apple.context, registry)

        monkeypatch.setattr(SdkCatalog, "manifests", lambda catalog: [apple.sdk, desktop.sdks[0]])
        assert consumers.sdk(None, Configuration.RELEASE) == desktop.sdks[0].folder / desktop.sdks[0].slices[0].files["cmake"]

        monkeypatch.setattr(SdkCatalog, "manifests", lambda catalog: [apple.sdk])
        with pytest.raises(IncompatibleSdkError, match=re.escape('Build it with "haylen sdk build --target player --config Release".')):
            consumers.sdk(None, Configuration.RELEASE)

    def test_a_way_from_the_sources_runs_the_app_on_the_headless_host_once_it_built(self, tmp_path, monkeypatch):
        monkeypatch.setattr(Host, "system", staticmethod(lambda: "linux"))
        monkeypatch.setattr(LinuxToolchain, "compilers", staticmethod(lambda: (Path("/usr/bin/clang"), Path("/usr/bin/clang++"))))
        recorded = RecordedCommands(tmp_path)
        monkeypatch.setattr(Repository, "ENGINE_BUILDS", tmp_path / "engine")
        monkeypatch.setattr(ShaderCompiler, "path", staticmethod(lambda context: tmp_path / "haylen-shaderc"))
        registry = BackendRegistry(recorded.context, [("player", lambda: PlayerBackend)], [])

        Consumers(recorded.context, registry).run(["subdirectory"], "Release", None)

        tree = tmp_path / "engine" / "consumers" / "subdirectory-release"
        environment = recorded.options[0]["env"]
        assert (environment["CC"], environment["CXX"]) == ("/usr/bin/clang", "/usr/bin/clang++")
        assert not any("_COMPILER=" in part for part in recorded.commands[0]), "CMake warns about the option of a language that a project lacks."
        assert recorded.commands[1] == ["cmake", "--build", str(tree), "--config", "Release", "--parallel", "4"]
        assert recorded.commands[2] == [str(tree / "bin" / Host.executable(Consumers.HEADLESS)), str(tree / "package"), "--frames", "600", "--", "--quit"]
