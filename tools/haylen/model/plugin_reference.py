from collections.abc import Mapping
from dataclasses import dataclass
from types import MappingProxyType

from haylen.core.frozen import Frozen


@dataclass(frozen=True)
class PluginReference:
    """A plugin that `haylen.json` lists, with where it comes from, the values of its parameters and its settings. Without `path`, `git` and `archive` it is the folder `plugins/<id>/` of the app. A `path` alone is absolute or relative to the app folder. A `git` is a repository at `ref`, a branch, tag or commit, an `archive` is a zip file that an address or a path relative to the app folder names, and a `path` next to either names the plugin folder inside it."""

    APP_ORIGIN = 'the "plugins" of the app'

    id: str
    path: str | None
    git: str | None
    ref: str | None
    archive: str | None
    parameters: Mapping[str, object]
    # The settings that the app gives the plugin, or none.
    settings: Mapping[str, object] | None = None
    # Where `haylen.json` lists the plugin, which `project inspect` shows: the plugins of the app or a build profile.
    origin: str = APP_ORIGIN

    @staticmethod
    def parse(identifier: str, entry: Mapping[str, object], origin: str = APP_ORIGIN) -> PluginReference:
        """Reads an entry that follows the schema of the `plugins` section, with where `haylen.json` lists it."""
        parameters = Frozen.freeze(dict(entry.get("parameters", {})))
        settings = Frozen.freeze(dict(entry["settings"])) if "settings" in entry else None
        path = entry.get("path")
        git = entry.get("git")
        ref = entry.get("ref")
        archive = entry.get("archive")
        return PluginReference(
            identifier, str(path) if path else None, str(git) if git else None, str(ref) if ref else None, str(archive) if archive else None, parameters or MappingProxyType({}), settings, origin
        )

    @property
    def is_external(self) -> bool:
        """Tells whether the plugin lives outside the folder `plugins/<id>/` of the app."""
        return self.path is not None or self.git is not None or self.archive is not None
