import re
from pathlib import Path
from types import MappingProxyType

import pytest

from haylen.cmake.cmake_tree import CMakeTree
from haylen.cmake.engine_sdk_tree import EngineSdkTree
from haylen.core.errors.incompatible_sdk_error import IncompatibleSdkError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.host import Host
from haylen.core.repository import Repository
from haylen.extensions.backend_registry import BackendRegistry
from haylen.model.configuration import Configuration
from haylen.model.host_tool import HostTool
from haylen.model.sdk_manifest import SdkManifest
from haylen.model.sdk_request import SdkRequest
from haylen.model.sdk_slice import SdkSlice
from haylen.model.target import Target
from haylen.model.target_environment import TargetEnvironment
from haylen.model.xr_runtime import XrRuntime
from haylen.platforms.desktop.desktop_backend import DesktopBackend
from haylen.platforms.desktop.desktop_port import DesktopPort
from haylen.platforms.player.player_backend import PlayerBackend
from haylen.platforms.web.web_backend import WebBackend
from haylen.platforms.web.web_port import WebPort
from haylen.sdk.sdk_folder import SdkFolder
from haylen.sdk.sdk_selector import SdkSelector
from haylen.toolchains.linux_toolchain import LinuxToolchain
from tests.support.recorded_commands import RecordedCommands
from tests.support.sdk_licenses import SdkLicenses
from tests.support.tooling_fixture import ToolingFixture


class DesktopPortTest:
    """The desktop and web engine ports build the SDKs that the desktop, player and web backends build apps against, matched by what their targets describe, and keep the slices of their folder that the same sources built."""

    @staticmethod
    def registry(fixture: ToolingFixture) -> BackendRegistry:
        backends = [(backend.NAME, lambda backend=backend: backend) for backend in (DesktopBackend, PlayerBackend, WebBackend)]
        ports = [(port.NAME, lambda port=port: port) for port in (DesktopPort, WebPort)]
        return BackendRegistry(fixture.context, backends, ports)

    def test_every_target_finds_its_engine_port_by_what_it_describes(self, tmp_path: Path):
        registry = DesktopPortTest.registry(ToolingFixture(tmp_path))
        registry.require_healthy()
        found = {target.name: registry.port_for(target) for target in registry.targets()}
        assert {name: (port.name, port_target.name) for name, (port, port_target) in found.items()} == {
            "windows": ("desktop", "desktop-windows"),
            "linux": ("desktop", "desktop-linux"),
            "player": ("desktop", f"desktop-{Host.system()}"),
            "web": ("web", "web"),
        }

    @staticmethod
    def install(recorded: RecordedCommands, command: list[str]) -> None:
        """Records a command and writes what an install of the SDK component would, the CMake package and the libraries."""
        recorded.commands.append(command)
        if command[:2] == ["cmake", "--install"]:
            prefix = Path(command[command.index("--prefix") + 1])
            for name in (
                "lib/cmake/haylen/haylen-config.cmake",
                "lib/libhaylen.a",
                "lib/libhaylen-runtime.a",
                "lib/libhaylen-lua.a",
                "lib/haylen-player.o",
                "lib/libhaylen-server.a",
                "lib/libhaylen-test.a",
            ):
                (prefix / name).parent.mkdir(parents=True, exist_ok=True)
                (prefix / name).write_text(name, encoding="utf-8")
            SdkLicenses.install(prefix)

    def test_the_desktop_sdk_holds_the_players_the_dedicated_server_the_content_tool_and_the_model_tool(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        monkeypatch.setattr(Repository, "ENGINE_BUILDS", tmp_path / "engine")
        monkeypatch.setattr(EngineSdkTree, "is_current", lambda tree: True)
        monkeypatch.setattr(CMakeTree, "cache_value", lambda tree, name: "opengl" if name == "HAYLEN_GRAPHICS_APIS" else None)
        monkeypatch.setattr(LinuxToolchain, "compilers", staticmethod(lambda: (Path("/usr/bin/clang"), Path("/usr/bin/clang++"))))
        recorded = RecordedCommands(tmp_path)
        recorded.context.process.run = lambda command, **options: DesktopPortTest.install(recorded, [str(part) for part in command])
        programs = ("haylen", "haylen-headless", "haylen-server", "haylen-content", "haylen-model")
        tree = tmp_path / "engine" / "desktop-release" / "bin"
        tree.mkdir(parents=True)
        for name in programs:
            (tree / Host.executable(name)).write_text(name, encoding="utf-8")
        request = SdkRequest((f"desktop-{Host.system()}",), Configuration.RELEASE, None, ToolingFixture.REVISION, tmp_path / "sdk")

        manifest = DesktopPort(recorded.context).build_sdk(request)

        built = next(command for command in recorded.commands if command[:2] == ["cmake", "--build"])
        assert all(name in built for name in programs)
        assert sorted(tool.name for tool in manifest.host_tools) == sorted(programs)
        headless = manifest.slices[0].files["headless"]
        assert (tmp_path / "sdk" / headless).read_text(encoding="utf-8") == "haylen-headless"
        assert Path(headless).parent == Path(manifest.slices[0].files["player"]).parent
        assert manifest.slices[0].files["server"] == Path(headless).with_name(Host.executable("haylen-server")).as_posix()
        assert manifest.slices[0].libraries["haylen-server"].endswith("libhaylen-server.a")
        assert manifest.slices[0].libraries["haylen-test"].endswith("libhaylen-test.a")
        assert SdkManifest.load(tmp_path / "sdk").slices == manifest.slices

    def test_the_desktop_port_builds_only_the_sdk_of_this_machine(self, tmp_path: Path):
        fixture = ToolingFixture(tmp_path)
        foreign = "windows" if Host.system() != "windows" else "linux"
        request = SdkRequest((f"desktop-{foreign}",), Configuration.RELEASE, None, ToolingFixture.REVISION, tmp_path / "sdk")
        with pytest.raises(UnsupportedTargetError, match="builds only the SDK of this machine"):
            DesktopPort(fixture.context).build_sdk(request)
        report = DesktopPort(fixture.context).check_environment(f"desktop-{foreign}")
        assert any(f'only on a "{foreign}" machine' in problem for problem in report.problems)

    def test_the_desktop_port_of_linux_needs_clang_lld_and_the_archiver_of_llvm(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        monkeypatch.setattr(Host, "system", staticmethod(lambda: "linux"))
        report = DesktopPort(ToolingFixture(tmp_path).context).check_environment("desktop-linux")
        assert [tool.name for tool in report.tools] == ["cmake", "clang", "clang++", "ld.lld", "llvm-ar", "ninja", "haylen-shaderc"]
        assert DesktopPort(ToolingFixture(tmp_path).context).describe().target("desktop-linux").target.toolchain == "clang"

    def test_a_linux_sdk_of_another_toolchain_serves_no_linux_app(self, tmp_path: Path):
        folder = SdkFolder(tmp_path / "sdk", "desktop", "1.0.0", ToolingFixture.REVISION, Configuration.RELEASE)
        folder.begin()
        folder.slice_folder("linux-x86_64")
        manifest = folder.save(DesktopPortTest.slice_of("x86_64", "gnu"), ())
        target = Target(
            name="linux", system="linux", environment=TargetEnvironment.HOST, architectures=MappingProxyType({"x86_64": "x86_64-linux-gnu"}), toolchain="clang", minimum_system_version="2.39"
        )
        with pytest.raises(IncompatibleSdkError, match=re.escape('is built for the interface "x86_64-linux-gnu" with "gnu", and the target needs "x86_64-linux-gnu" with "clang".')):
            SdkSelector((manifest,), ToolingFixture.REVISION).select(target, Configuration.RELEASE, None, ())

    def test_the_desktop_port_of_windows_needs_git_for_its_patches_and_perl_and_nasm_for_openssl(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        monkeypatch.setattr(Host, "system", staticmethod(lambda: "windows"))
        report = DesktopPort(ToolingFixture(tmp_path).context).check_environment("desktop-windows")
        assert [tool.name for tool in report.tools] == ["cmake", "git", "perl", "nasm", "haylen-shaderc"]

    def test_the_desktop_port_of_macos_needs_the_metal_toolchain_of_xcode(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        monkeypatch.setattr(Host, "system", staticmethod(lambda: "macos"))
        report = DesktopPort(ToolingFixture(tmp_path).context).check_environment("desktop-macos")
        assert [tool.name for tool in report.tools] == ["cmake", "Xcode", "Metal toolchain", "ninja", "haylen-shaderc"]

    @staticmethod
    def slice_of(architecture: str, toolchain: str = "clang") -> SdkSlice:
        return SdkSlice(
            "linux",
            TargetEnvironment.HOST,
            (architecture,),
            f"{architecture}-linux-gnu",
            toolchain,
            "libstdc++",
            "2.39",
            ("vulkan",),
            XrRuntime.WINDOW,
            frozenset(),
            MappingProxyType({SdkSlice.ENGINE: "lib/libhaylen.a", SdkSlice.LUA: "lib/libhaylen-lua.a"}),
            MappingProxyType({}),
            SdkLicenses.ENTRIES,
            SdkSlice.Linkage.STATIC,
        )

    def test_a_folder_keeps_the_slices_of_the_same_sources_and_configuration(self, tmp_path: Path):
        folder = SdkFolder(tmp_path / "sdk", "desktop", "1.0.0", ToolingFixture.REVISION, Configuration.RELEASE)
        folder.begin()
        folder.slice_folder("linux-x86_64")
        folder.save(DesktopPortTest.slice_of("x86_64"), (HostTool(name="haylen-content", system="linux", architecture="x86_64", path="linux-x86_64/bin/haylen-content"),))
        folder.begin()
        folder.slice_folder("linux-arm64")
        manifest = folder.save(DesktopPortTest.slice_of("arm64"), (HostTool(name="haylen-content", system="linux", architecture="arm64", path="linux-arm64/bin/haylen-content"),))
        assert [entry.architectures for entry in manifest.slices] == [("x86_64",), ("arm64",)]
        assert [tool.architecture for tool in manifest.host_tools] == ["x86_64", "arm64"]

        rebuilt = folder.save(DesktopPortTest.slice_of("arm64"), ())
        assert [entry.architectures for entry in rebuilt.slices] == [("x86_64",), ("arm64",)]

        other = SdkFolder(tmp_path / "sdk", "desktop", "1.0.0", "b" * 64, Configuration.RELEASE)
        other.begin()
        assert not (tmp_path / "sdk" / "linux-x86_64").exists()
        assert [entry.architectures for entry in other.save(DesktopPortTest.slice_of("arm64"), ()).slices] == [("arm64",)]
