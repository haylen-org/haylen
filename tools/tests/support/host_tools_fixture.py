import json
from pathlib import Path

from haylen.content.content_tool import ContentTool
from haylen.content.model_tool import ModelTool
from haylen.core.host import Host
from haylen.core.repository import Repository
from haylen.model.sdk_manifest import SdkManifest
from tests.support.sdk_licenses import SdkLicenses


class HostToolsFixture:
    """An installed SDK that holds the content tool and the model tool."""

    REVISION = "a" * 64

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
                    "shaderLanguages": [],
                    "xrRuntimes": [],
                    "capabilities": [],
                    "linkage": "static",
                    "libraries": {"haylen": "lib/libhaylen.a", "haylen-runtime": "lib/libhaylen-runtime.a", "haylen-lua": "lib/libhaylen-lua.a", "haylen-player": "lib/haylen-player.o"},
                    "licenses": SdkLicenses.write(folder),
                }
            ],
            "hostTools": [{"name": name, "system": system or Host.system(), "architecture": Host.architecture(), "path": f"bin/{Host.executable(name)}"} for name in names],
        }
        folder.mkdir(parents=True, exist_ok=True)
        (folder / SdkManifest.FILE).write_text(json.dumps(document), encoding="utf-8")
        if tool:
            (folder / "bin").mkdir()
            for name in names:
                (folder / "bin" / Host.executable(name)).write_bytes(b"")
        return SdkManifest.load(folder)
