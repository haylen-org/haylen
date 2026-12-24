import json
from collections.abc import Sequence
from pathlib import Path

from haylen.core.tooling_context import ToolingContext
from haylen.extensions.backend_registry import BackendRegistry
from haylen.model.shader_features import ShaderFeatures
from haylen.sdk.host_tools import HostTools


class ContentTool:
    """The content tool `haylen-content`, a host tool of the desktop SDK that builds, stages, verifies, inspects, compares and publishes protected releases and writes the bootstrap of release builds with the format library of the engine. The tooling finds it in an installed SDK of this machine that was built from the engine sources of this checkout, which the app commands that build in Release build first through the engine port whose SDK carries it when no installed SDK holds it. It prints key IDs and public keys only, so its output may reach the log of a command."""

    TOOL = HostTools.Tool(name="haylen-content", title="content tool", purpose="which writes the packages and the protected releases of apps")

    def __init__(self, context: ToolingContext, executable: Path) -> None:
        self.context = context
        self.executable = executable

    @staticmethod
    def locate(context: ToolingContext, registry: BackendRegistry) -> ContentTool:
        """Finds the content tool in the installed SDKs, or fails with the command that builds the SDK of this machine, which carries it."""
        return ContentTool(context, HostTools.locate(context, registry, ContentTool.TOOL))

    def run(self, arguments: Sequence[object]) -> None:
        """Runs a command of the tool quietly into the log of the command."""
        self.context.process.run([self.executable, *arguments])

    def capture(self, arguments: Sequence[object]) -> str:
        """Runs a command of the tool whose report the developer reads, such as a verification, and returns it."""
        return self.context.process.capture([self.executable, *arguments])

    def shader_features(self, app: Path) -> ShaderFeatures:
        """The features of the shaders of 3D that the features of 3D of the `haylen.json` of an app leave out, and whether it draws in 3D, which the compiler of its surface and raw shaders takes."""
        report = json.loads(self.capture(["features", "--app", app, "--json"]))
        return ShaderFeatures(
            draws3d=bool(report["draws3d"]),
            left_out=tuple(report["leftOut"]),
            names=tuple(report["features"]),
            kept=tuple(report["kept"]),
            kept_by={name: tuple(owners) for name, owners in report["keptBy"].items()},
        )
