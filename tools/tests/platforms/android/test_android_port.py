from pathlib import Path

import pytest

from haylen.core.errors.incompatible_sdk_error import IncompatibleSdkError
from haylen.core.repository import Repository
from haylen.model.configuration import Configuration
from haylen.model.sdk_join_request import SdkJoinRequest
from haylen.model.sdk_manifest import SdkManifest
from haylen.model.sdk_request import SdkRequest
from haylen.model.sdk_slice import SdkSlice
from haylen.platforms.android.android_platform import AndroidPlatform
from haylen.platforms.android.android_port import AndroidPort
from haylen.toolchains.android_ndk import AndroidNdk
from haylen.toolchains.gradle import Gradle
from haylen.toolchains.shader_compiler import ShaderCompiler
from tests.support.recorded_commands import RecordedCommands
from tests.support.sdk_licenses import SdkLicenses
from tests.support.tooling_fixture import ToolingFixture


class AndroidPortTest:
    """The SDK that the Android engine port installs: a slice for each ABI and the parts that every ABI shares, the same whether one machine builds all of it or several build an ABI each and join them."""

    @pytest.fixture
    def machine(self, tmp_path, monkeypatch) -> RecordedCommands:
        monkeypatch.setattr(ShaderCompiler, "path", lambda context: tmp_path / "haylen-shaderc")
        monkeypatch.setattr(Gradle, "path", lambda context: tmp_path / "gradle")
        (tmp_path / "android-sdk" / "ndk" / AndroidNdk.VERSION).mkdir(parents=True)
        recorded = RecordedCommands(tmp_path, {"ANDROID_HOME": str(tmp_path / "android-sdk")})
        recorded.context.process.run = lambda command, **options: self.run(recorded, [str(part) for part in command])
        return recorded

    def run(self, recorded: RecordedCommands, command: list[str]) -> None:
        """Records a command and writes what the tool would, so the port finds the files of each step."""
        recorded.commands.append(command)
        if "-S" in command:
            options = [part[2:] for part in command if part.startswith("-D")]
            tree = Path(command[command.index("-B") + 1])
            (tree / "CMakeCache.txt").write_text("\n".join([*options, "varn_SOURCE_DIR=varn"]), encoding="utf-8")
            (tree / AndroidPort.LIBRARIES_FILE).write_text("{}", encoding="utf-8")
        elif command[:2] == ["cmake", "--install"]:
            tree = Path(command[2])
            prefix = Path(command[command.index("--prefix") + 1])
            files = {f"lib/{file}": f"{file} of {tree.name}" for file in (*AndroidPort.SDK_LIBRARIES.values(), "cmake/haylen/haylen-config.cmake")}
            if f"{AndroidPort.SHADERS_OPTION}=ON" in (tree / "CMakeCache.txt").read_text(encoding="utf-8"):
                files[f"{SdkSlice.SHADERS_FOLDER.as_posix()}/haylen-shaders/mesh3d.shader"] = "mesh3d"
            for name, text in files.items():
                (prefix / name).parent.mkdir(parents=True, exist_ok=True)
                (prefix / name).write_text(text, encoding="utf-8")
            SdkLicenses.install(prefix)
        elif Path(command[0]).name == "gradle":
            maven = Path(next(part for part in command if part.startswith("-PhaylenMavenDir=")).partition("=")[2])
            (maven / "dev" / "haylen").mkdir(parents=True)
            (maven / "dev" / "haylen" / "haylen.aar").write_text("haylen", encoding="utf-8")

    def build(self, machine: RecordedCommands, monkeypatch: pytest.MonkeyPatch, folder: Path, abis: tuple[str, ...], *, slices_only: bool = False) -> SdkManifest:
        """Builds an SDK as a machine of its own does, with build trees that no other one shares."""
        monkeypatch.setattr(Repository, "ENGINE_BUILDS", folder.parent / f"{folder.name}-trees")
        return AndroidPort(machine.context).build_sdk(SdkRequest(("android",), Configuration.RELEASE, abis, ToolingFixture.REVISION, folder, slices_only=slices_only))

    @staticmethod
    def files(folder: Path) -> dict[str, bytes]:
        return {path.relative_to(folder).as_posix(): path.read_bytes() for path in sorted(folder.rglob("*")) if path.is_file()}

    def test_an_sdk_that_joins_the_abis_of_three_machines_holds_the_files_of_one_built_whole(self, machine, monkeypatch, tmp_path):
        whole = self.build(machine, monkeypatch, tmp_path / "whole", AndroidNdk.ABIS)
        machine.commands.clear()

        slices = [self.build(machine, monkeypatch, tmp_path / abi, (abi,), slices_only=abi != "arm64-v8a") for abi in reversed(AndroidNdk.ABIS)]
        joined = AndroidPort(machine.context).join_sdks(SdkJoinRequest(tuple(slices), tmp_path / "joined"))

        assert AndroidPortTest.files(joined.folder) == AndroidPortTest.files(whole.folder)
        assert [entry.abi for entry in joined.slices] == list(AndroidNdk.ABIS)
        assert (joined.file(AndroidPlatform.MAVEN_FILE) / "dev" / "haylen" / "haylen.aar").is_file()
        assert {(joined.folder / entry.files[SdkSlice.SHADERS] / "haylen-shaders" / "mesh3d.shader").is_file() for entry in joined.slices} == {True}
        assert len([command for command in machine.commands if f"-D{AndroidPort.SHADERS_OPTION}=ON" in command]) == 1
        assert len([command for command in machine.commands if Path(command[0]).name == "gradle"]) == 1

    def test_slices_join_only_with_an_sdk_that_holds_the_shared_parts(self, machine, monkeypatch, tmp_path):
        slices = tuple(self.build(machine, monkeypatch, tmp_path / abi, (abi,), slices_only=True) for abi in AndroidNdk.ABIS)

        with pytest.raises(IncompatibleSdkError, match='without "--slices-only"'):
            AndroidPort(machine.context).join_sdks(SdkJoinRequest(slices, tmp_path / "joined"))
        assert not (tmp_path / "joined").exists()
