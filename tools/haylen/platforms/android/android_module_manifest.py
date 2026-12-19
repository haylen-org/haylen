import re
import xml.etree.ElementTree
from pathlib import Path


class AndroidModuleManifest:
    """The manifest of the Android library module of a plugin, read for what it brings to the merged manifest of the app, its permissions, its components and its meta-data, and for the plugin class that its meta-data names, with the names that start with a dot completed by the namespace of the module."""

    ANDROID = "{http://schemas.android.com/apk/res/android}"
    TOOLS = "{http://schemas.android.com/tools}"
    COMPONENTS = ("activity", "activity-alias", "service", "receiver", "provider")
    NAMESPACE = re.compile(r'namespace\s*=\s*"([^"]+)"')
    # The prefix of the meta-data entry whose value names the plugin class of the module.
    PLUGIN_CLASS = "dev.haylen.plugin."

    @staticmethod
    def needs(module: Path) -> list[tuple[str, str]]:
        """The tags and names that the module adds, leaving out the names that read a placeholder and the entries that it removes."""
        root = AndroidModuleManifest.root(module)
        needs = []
        for element in root.iter():
            name = element.get(f"{AndroidModuleManifest.ANDROID}name", "")
            if element.tag not in ("uses-permission", "meta-data", *AndroidModuleManifest.COMPONENTS) or not name or "${" in name:
                continue
            if element.get(f"{AndroidModuleManifest.TOOLS}node") == "remove":
                continue
            needs.append((element.tag, AndroidModuleManifest.completed(module, name)))
        return needs

    @staticmethod
    def plugin_class(module: Path, identifier: str) -> str | None:
        """The plugin class that the `dev.haylen.plugin.<id>` meta-data of the module names, or nothing for a module without one."""
        for element in AndroidModuleManifest.root(module).iter("meta-data"):
            if element.get(f"{AndroidModuleManifest.ANDROID}name") == AndroidModuleManifest.PLUGIN_CLASS + identifier:
                return AndroidModuleManifest.completed(module, element.get(f"{AndroidModuleManifest.ANDROID}value", ""))
        return None

    @staticmethod
    def root(module: Path) -> xml.etree.ElementTree.Element:
        return xml.etree.ElementTree.parse(module / "src" / "main" / "AndroidManifest.xml").getroot()

    @staticmethod
    def completed(module: Path, name: str) -> str:
        """Completes a name that starts with a dot with the namespace of the build script of the module, which names the package of its classes."""
        if not name.startswith("."):
            return name
        script = module / "build.gradle.kts"
        found = AndroidModuleManifest.NAMESPACE.search(script.read_text(encoding="utf-8")) if script.is_file() else None
        return found[1] + name if found else name
