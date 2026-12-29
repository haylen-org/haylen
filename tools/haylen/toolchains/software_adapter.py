from pathlib import Path
from typing import ClassVar

from haylen.core.host import Host
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.toolchains.download import Download


class SoftwareAdapter:
    """The pinned software adapter of Direct3D, the WARP that Microsoft ships as a NuGet package, which the GPU tests of Windows draw on in place of the one of the system. The WARP of Windows build 26100 never ends one of the largest programs of the 3D renderer and loses its device in another. The package unpacks with its license into `.tools/warp-<version>`, so a new pin downloads its own release, and no SDK and no app carries it."""

    VERSION = "1.0.23"
    SHA256 = "700769c2beeea43561f0a0e4337532fbd712be37db8a005ab72f17823f34f3f5"
    URL = f"https://api.nuget.org/v3-flatcontainer/microsoft.direct3d.warp/{VERSION}/microsoft.direct3d.warp.{VERSION}.nupkg"
    FOLDER = Repository.TOOLS / f"warp-{VERSION}"
    ARCHITECTURES: ClassVar[dict[str, str]] = {"x86_64": "x64", "arm64": "arm64"}

    @staticmethod
    def path(context: ToolingContext) -> Path:
        """The library for the processor of this Windows machine, which the first call downloads."""
        library = SoftwareAdapter.FOLDER / "build" / "native" / "bin" / SoftwareAdapter.ARCHITECTURES[Host.architecture()] / "d3d10warp.dll"
        if not library.exists():
            Download.archive(SoftwareAdapter.URL, SoftwareAdapter.SHA256, SoftwareAdapter.FOLDER, library, "", context.terminal, runnable=False)
        return library
