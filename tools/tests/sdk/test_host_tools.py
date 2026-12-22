import json
from pathlib import Path

import pytest

from haylen.content.content_tool import ContentTool
from haylen.content.model_tool import ModelTool
from haylen.core.errors.incompatible_sdk_error import IncompatibleSdkError
from haylen.core.host import Host
from haylen.core.repository import Repository
from haylen.model.sdk_manifest import SdkManifest
from haylen.sdk.host_tools import HostTools


class HostToolsTest:
    REVISION = "a" * 64
    BUILD = 'Build it with "haylen sdk build --target host".'

    @staticmethod
    def sdk(folder: Path, configuration: str = "Release", revision: str = REVISION, system: str | None = None, tool: bool = True) -> SdkManifest:
        """Writes an SDK manifest whose host tools hold the content tool and the model tool of this machine, or of another system."""
        names = (ContentTool.TOOL.name, ModelTool.TOOL.name)
        document = {
            "format": 1,
            "port": "desktop",
            "portVersion": "1.0.0",
            "engineVersion": Repository.engine_version(),
            "revision": revision,
            "configuration": configuration,
            "slices": [
                {
                    "system": Host.system(),
                    "environment": "host",
                    "architectures": [Host.architecture()],
                    "abi": "host",
                    "toolchain": "host",
                    "runtime": "host",
                    "minimumSystemVersion": "1.0",
                    "graphicsApis": [],
                    "xrRuntimes": [],
                    "capabilities": [],
                    "linkage": "static",
                    "libraries": {"haylen": "lib/libhaylen.a", "haylen-runtime": "lib/libhaylen-runtime.a", "haylen-lua": "lib/libhaylen-lua.a", "haylen-player": "lib/haylen-player.o"},
                }
            ],
            "hostTools": [{"name": name, "system": system or Host.system(), "architecture": Host.architecture(), "path": f"bin/{Host.executable(name)}"} for name in names],
        }
        folder.mkdir(parents=True)
        (folder / SdkManifest.FILE).write_text(json.dumps(document), encoding="utf-8")
        if tool:
            (folder / "bin").mkdir()
            for name in names:
                (folder / "bin" / Host.executable(name)).write_bytes(b"")
        return SdkManifest.load(folder)

    def test_finds_the_tool_of_this_machine_in_a_current_sdk_and_prefers_a_release_sdk(self, tmp_path):
        debug = HostToolsTest.sdk(tmp_path / "debug", "Debug")
        release = HostToolsTest.sdk(tmp_path / "release")

        assert HostTools.find([debug, release], ContentTool.TOOL, HostToolsTest.REVISION, HostToolsTest.BUILD) == release.folder / "bin" / Host.executable(ContentTool.TOOL.name)
        assert HostTools.find([debug], ModelTool.TOOL, HostToolsTest.REVISION, HostToolsTest.BUILD) == debug.folder / "bin" / Host.executable(ModelTool.TOOL.name)

    def test_never_runs_a_tool_of_other_sources_another_system_or_a_missing_file(self, tmp_path):
        stale = HostToolsTest.sdk(tmp_path / "stale", revision="b" * 64)
        foreign = HostToolsTest.sdk(tmp_path / "foreign", system="otheros")
        incomplete = HostToolsTest.sdk(tmp_path / "incomplete", tool=False)

        with pytest.raises(IncompatibleSdkError) as raised:
            HostTools.find([stale, foreign, incomplete], ContentTool.TOOL, HostToolsTest.REVISION, HostToolsTest.BUILD)

        message = raised.value.message
        assert f'No installed SDK holds the content tool "{ContentTool.TOOL.name}" for "{Host.system()}"' in message
        assert HostToolsTest.BUILD in message
        assert "built from other engine sources" in message
        assert "which does not exist" in message
        assert "foreign" not in message
