import re
import xml.etree.ElementTree
from pathlib import Path


class AndroidModuleManifest:
    """The manifest of the Android library module of a plugin, read for what it brings to the merged manifest of the app, its permissions, its components, its meta-data and the actions that bind its services, with the names of its components completed by the namespace of the module."""

    ANDROID = "{http://schemas.android.com/apk/res/android}"
    TOOLS = "{http://schemas.android.com/tools}"
    COMPONENTS = ("activity", "activity-alias", "service", "receiver", "provider")
    NAMESPACE = re.compile(r'namespace\s*=\s*"([^"]+)"')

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
            needs.append((element.tag, AndroidModuleManifest.completed(module, name) if element.tag in AndroidModuleManifest.COMPONENTS else name))
        return needs

    @staticmethod
    def service_actions(root: xml.etree.ElementTree.Element) -> frozenset[str]:
        """The actions of the intent filters of the services under an element of a manifest, through which the system binds them, such as the media browser that the media center of a car binds."""
        return frozenset(action.get(f"{AndroidModuleManifest.ANDROID}name", "") for service in root.iter("service") for action in service.iter("action"))

    @staticmethod
    def has_launcher(root: xml.etree.ElementTree.Element) -> bool:
        """Whether an activity under an element of a manifest joins the launcher of the device."""
        categories = (category for activity in root.iter("activity") for category in activity.iter("category"))
        return any(category.get(f"{AndroidModuleManifest.ANDROID}name") == "android.intent.category.LAUNCHER" for category in categories)

    @staticmethod
    def root(module: Path) -> xml.etree.ElementTree.Element:
        return xml.etree.ElementTree.parse(module / "src" / "main" / "AndroidManifest.xml").getroot()

    @staticmethod
    def completed(module: Path, name: str) -> str:
        """Completes the class of a component that starts with a dot or has none with the namespace of the build script of the module, as the merge of the manifests does."""
        if name.find(".") > 0:
            return name
        script = module / "build.gradle.kts"
        found = AndroidModuleManifest.NAMESPACE.search(script.read_text(encoding="utf-8")) if script.is_file() else None
        return f"{found[1]}.{name.removeprefix('.')}" if found else name
