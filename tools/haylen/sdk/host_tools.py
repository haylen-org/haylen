from collections.abc import Sequence
from dataclasses import dataclass
from pathlib import Path

from haylen.core.errors.incompatible_sdk_error import IncompatibleSdkError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.host import Host
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.extensions.backend_registry import BackendRegistry
from haylen.model.configuration import Configuration
from haylen.model.sdk_manifest import SdkManifest
from haylen.model.target_environment import TargetEnvironment
from haylen.sdk.sdk_catalog import SdkCatalog


class HostTools:
    """Finds the host tools of this machine, such as the content tool and the model tool, in the installed SDKs that were built from the engine sources of this checkout, and names the targets of this machine whose engine port builds an SDK that carries one."""

    @dataclass(frozen=True)
    class Tool:
        """A host tool by its name in the manifests of SDKs, such as `haylen-content`, with what people call it, such as "content tool", and what it does, such as "which writes the packages and the protected releases of apps"."""

        name: str
        title: str
        purpose: str

    @staticmethod
    def locate(context: ToolingContext, registry: BackendRegistry, tool: Tool) -> Path:
        """Finds the tool in the installed SDKs, or fails with the command that builds the SDK of this machine, which carries it."""
        hosts = HostTools.host_targets(registry, tool.name)
        if hosts:
            commands = " or ".join(f'"haylen sdk build --target {target}"' for target in hosts)
            build = f"Build the SDK of this machine, which carries it, with {commands}."
        else:
            build = "Install the engine port that builds the SDK of this machine, which carries it, and build that SDK."
        manifests = SdkCatalog(context.environment).manifests()
        return HostTools.find(manifests, tool, context.engine_revision.read(), build)

    @staticmethod
    def host_targets(registry: BackendRegistry, name: str) -> tuple[str, ...]:
        """The targets of this machine, in the order of their names, whose engine port builds an SDK that carries the tool `name`."""
        names = []
        for target in registry.targets():
            system = target.target
            if system.system != Host.system() or system.environment is not TargetEnvironment.HOST or Host.system() not in target.hosts:
                continue
            try:
                port, _ = registry.port_for(target)
            except UnsupportedTargetError:
                continue
            if name in port.description.host_tools:
                names.append(target.name)
        return tuple(sorted(names))

    @staticmethod
    def find(manifests: Sequence[SdkManifest], tool: Tool, revision: str, build: str) -> Path:
        """Returns the tool of this system and architecture from the SDKs of the current engine sources, from a Release SDK first, or fails with the sentence `build` that says how to install it."""
        system = Host.system()
        architecture = Host.architecture()
        reasons: list[str] = []
        ordered = sorted(manifests, key=lambda manifest: manifest.configuration is not Configuration.RELEASE)
        for manifest in ordered:
            for entry in manifest.host_tools:
                if entry.name != tool.name or entry.system != system or entry.architecture != architecture:
                    continue
                shown = f"`{Repository.shown(manifest.folder)}`"
                path = manifest.path(entry.path)
                if manifest.revision != revision:
                    reasons.append(f"The SDK {shown} holds it, built from other engine sources than the ones of this checkout.")
                elif not path.is_file():
                    reasons.append(f"The SDK {shown} names `{Repository.shown(path)}`, which does not exist.")
                else:
                    return path

        lead = f'No installed SDK holds the {tool.title} "{tool.name}" for "{system}" on "{architecture}", {tool.purpose}. {build}'
        if not reasons:
            raise IncompatibleSdkError(lead)
        lines = "\n".join(f"  {reason}" for reason in reasons)
        raise IncompatibleSdkError(f"{lead}\n{lines}")
