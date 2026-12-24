import os
from collections.abc import Iterable, Mapping
from dataclasses import dataclass
from pathlib import Path

from haylen.core.errors.missing_toolchain_error import MissingToolchainError
from haylen.core.file_suffix import FileSuffix
from haylen.core.host import Host
from haylen.core.repository import Repository
from haylen.model.core_contributions import CoreContributions
from haylen.model.merged_contribution import MergedContribution
from haylen.model.resolved_plugin import ResolvedPlugin


@dataclass(frozen=True)
class ToolExtension:
    """A tool extension of a plugin for one target, from its `toolExtension` contribution: the kinds of tasks it runs, the Python module that uv runs from the folder `tooling` of the plugin or the prebuilt executable of each machine, and what it takes, the suffixes of files, the commands and the package formats."""

    # The folder of a plugin that holds the Python package of its extensions, with its `pyproject.toml` and `uv.lock`.
    TOOLING = "tooling"
    SECONDS = 600

    name: str
    kinds: tuple[str, ...]
    plugin: ResolvedPlugin
    python: str | None
    executables: Mapping[str, str]
    files: tuple[str, ...]
    commands: tuple[str, ...]
    formats: tuple[str, ...]
    seconds: int
    origin: str

    @staticmethod
    def of(plugins: Iterable[ResolvedPlugin], contributions: Iterable[MergedContribution], kind: str | None = None) -> tuple[ToolExtension, ...]:
        """The tool extensions of the merged contributions of the plugins of a project in the order of the plugins, or those that run tasks of one kind."""
        owners = {plugin.id: plugin for plugin in plugins}
        found = [ToolExtension.read(contribution, owners[contribution.owners[0]]) for contribution in contributions if contribution.type == CoreContributions.TOOL_EXTENSION]
        order = list(owners)
        found.sort(key=lambda extension: order.index(extension.plugin.id))
        return tuple(extension for extension in found if kind is None or kind in extension.kinds)

    @staticmethod
    def read(contribution: MergedContribution, plugin: ResolvedPlugin) -> ToolExtension:
        python = contribution.field("python")
        return ToolExtension(
            name=str(contribution.field("name")),
            kinds=tuple(contribution.field("kinds", ())),
            plugin=plugin,
            python=str(python["module"]) if python is not None else None,
            executables=contribution.field("executables", {}),
            files=tuple(contribution.field("files", ())),
            commands=tuple(contribution.field("commands", ())),
            formats=tuple(contribution.field("formats", ())),
            seconds=int(contribution.field("seconds", ToolExtension.SECONDS)),
            origin=contribution.origins[0],
        )

    @property
    def title(self) -> str:
        return f'The tool extension "{self.name}" of the plugin "{self.plugin.id}"'

    def takes(self, path: str) -> bool:
        """Whether the extension takes a file by the suffixes that its `files` name, such as `.tmx`."""
        return FileSuffix.ends_with(path, self.files)

    def command(self) -> list[object]:
        """The command that starts the extension on this machine: uv with the module and the lock of the folder `tooling` of the plugin, or the prebuilt executable of this machine."""
        if self.python is not None:
            tooling = self.plugin.folder / ToolExtension.TOOLING
            missing = [name for name in ("pyproject.toml", "uv.lock") if not (tooling / name).is_file()]
            if missing:
                raise MissingToolchainError(
                    f'{self.title} runs Python from `{Repository.shown(tooling)}`, which lacks {" and ".join(f'"{name}"' for name in missing)}. Add them to the plugin, with the command "uv lock" for the lock.'
                )
            return ["uv", "run", "--locked", "--quiet", "--project", tooling, "python", "-m", self.python]
        host = next((name for name, machine in CoreContributions.HOSTS.items() if machine == (Host.system(), Host.architecture())), f"{Host.system()}-{Host.architecture()}")
        relative = self.executables.get(host)
        if relative is None:
            named = ", ".join(f'"{name}"' for name in sorted(self.executables))
            raise MissingToolchainError(
                f'{self.title} has no executable for this machine, "{host}", only for {named}. Run the command on one of those machines, or ask for a version of the plugin that runs here.'
            )
        executable = Path(self.plugin.folder / relative)
        if not executable.is_file() or not os.access(executable, os.X_OK):
            raise MissingToolchainError(f'{self.title} names the executable `{Repository.shown(executable)}` for "{host}", which is no executable file. Add it to the plugin.')
        return [executable]
