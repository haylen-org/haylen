import json
from collections.abc import Mapping, Sequence

from haylen.core.frozen import Frozen
from haylen.model.resolved_plugin import ResolvedPlugin


class PluginList:
    """The file `haylen-plugins.json`, which the backends of the Apple platforms, Android and the web write into every product, with what the host of the platform needs before the package opens: the plugins whose native part runs on the platform, in load order, each with its id, its version, the values of its parameters with the defaults applied and the parts that the backend names for it, such as the class of its native part, the scenes it runs or its web module."""

    FILE = "haylen-plugins.json"

    @staticmethod
    def encode(plugins: Sequence[ResolvedPlugin], parts: Mapping[str, Mapping[str, object]]) -> bytes:
        """Writes the list of the plugins that `parts` names, in the load order of `plugins`."""
        entries = [{"id": plugin.id, "version": plugin.manifest.version.text, "parameters": Frozen.thaw(plugin.parameters), **parts[plugin.id]} for plugin in plugins if plugin.id in parts]
        return (json.dumps({"plugins": entries}, indent=4) + "\n").encode("utf-8")
