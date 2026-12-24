import xml.etree.ElementTree as ElementTree

from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.platforms.desktop.desktop_app import DesktopApp
from haylen.platforms.desktop.linux_categories import LinuxCategories


class LinuxEntries:
    """The desktop entry and the AppStream metainfo of a Linux app, which the backend completes from the files of the template, or the files of the app that the section `linux` puts in their place, with the name, the description, the categories, the executable, the icon, the window class, the publisher, the website, the URL schemes and the MIME types of the files of the app. A key or an element that the file gives wins, with a warning when `haylen.json` gives another value."""

    ENTRY = "resources/app.desktop"
    METAINFO = "resources/app.metainfo.xml"
    # The attribute that marks the translation of an element of the metainfo.
    LANGUAGE = "{http://www.w3.org/XML/1998/namespace}lang"

    def __init__(self) -> None:
        self.warnings: list[str] = []

    @staticmethod
    def entry_text(value: str) -> str:
        """Escapes a value of a desktop entry, whose strings take backslash escapes."""
        return value.replace("\\", "\\\\").replace("\n", "\\n").replace("\t", "\\t").replace("\r", "\\r")

    @staticmethod
    def keys(app: DesktopApp, schemes: tuple[str, ...], mime_types: tuple[str, ...]) -> dict[str, str]:
        """The keys of the desktop entry that come from `haylen.json`. An app without a category has no `Categories`, which the desktop entry specification leaves optional, and an app that links or files open hands each link, or the `file` URL of each file, to the executable after `--link`."""
        keys = {"Name": app.name, "Comment": app.description}
        categories = LinuxCategories.menu(app.category)
        if categories:
            keys["Categories"] = "".join(f"{category};" for category in categories)
        keys |= {"Exec": app.executable, "Icon": app.identifier, "StartupWMClass": app.identifier}
        if schemes or mime_types:
            keys["Exec"] = f"{app.executable} --link %u"
            keys["MimeType"] = "".join([*(f"x-scheme-handler/{scheme};" for scheme in schemes), *(f"{mime_type};" for mime_type in mime_types)])
        return keys

    def complete_entry(self, text: str, generated: dict[str, str], where: str) -> str:
        """Completes the `[Desktop Entry]` group of a desktop entry with the generated keys it lacks."""
        lines = text.splitlines()
        group = LinuxEntries.main_group(lines)
        if group is None:
            raise InvalidManifestError(f'The desktop entry `{where}` has no "[Desktop Entry]" group. Give it one.', origin=where)
        end = group.stop
        while end > group.start and not lines[end - 1].strip():
            end -= 1

        own = LinuxEntries.entry_keys(lines[group.start : end])
        added = []
        for key, value in generated.items():
            escaped = LinuxEntries.entry_text(value)
            if key not in own:
                added.append(f"{key}={escaped}")
            elif own[key] != escaped:
                self.warnings.append(f'The key "{key}" of `{where}` keeps its value "{own[key]}", while "haylen.json" gives "{escaped}".')
        return "\n".join([*lines[:end], *added, *lines[end:]]) + "\n"

    @staticmethod
    def main_group(lines: list[str]) -> range | None:
        """The lines of the `[Desktop Entry]` group of a desktop entry, before the groups of its actions, or nothing without the group."""
        title = next((index for index, line in enumerate(lines) if line.strip() == "[Desktop Entry]"), None)
        if title is None:
            return None
        return range(title + 1, next((index for index in range(title + 1, len(lines)) if lines[index].startswith("[")), len(lines)))

    @staticmethod
    def replace_key(text: str, key: str, value: str) -> str:
        """Gives a key of the `[Desktop Entry]` group of a completed desktop entry another value, and leaves the ones of its actions."""
        lines = text.splitlines()
        for index in LinuxEntries.main_group(lines) or ():
            if key in LinuxEntries.entry_keys([lines[index]]):
                lines[index] = f"{key}={value}"
        return "\n".join(lines) + "\n"

    @staticmethod
    def entry_keys(lines: list[str]) -> dict[str, str]:
        keys = {}
        for line in lines:
            if "=" in line and not line.lstrip().startswith("#"):
                key, _, value = line.partition("=")
                keys[key.strip()] = value.strip()
        return keys

    @staticmethod
    def has_categories(text: str) -> bool:
        """Whether the `[Desktop Entry]` group of a completed desktop entry lists categories, which an AppImage needs."""
        lines = text.splitlines()
        return bool(LinuxEntries.entry_keys([lines[index] for index in LinuxEntries.main_group(lines) or ()]).get("Categories"))

    @staticmethod
    def elements(app: DesktopApp) -> list[ElementTree.Element]:
        """The elements of the AppStream metainfo that come from `haylen.json`, in the order the specification lists them. The developer id is the identifier of the app without its last part, the domain of its publisher."""
        description = LinuxEntries.element("description")
        description.append(LinuxEntries.element("p", app.description))
        developer = LinuxEntries.element("developer", id=app.identifier.rsplit(".", 1)[0])
        developer.append(LinuxEntries.element("name", app.company))
        elements = [
            LinuxEntries.element("id", app.identifier),
            LinuxEntries.element("name", app.name),
            LinuxEntries.element("summary", app.description),
            description,
            developer,
            LinuxEntries.element("launchable", f"{app.identifier}.desktop", type="desktop-id"),
        ]
        categories = LinuxCategories.menu(app.category)
        if categories:
            listed = LinuxEntries.element("categories")
            for category in categories:
                listed.append(LinuxEntries.element("category", category))
            elements.append(listed)
        if app.website:
            elements.append(LinuxEntries.element("url", app.website, type="homepage"))
        return elements

    @staticmethod
    def element(tag: str, text: str | None = None, **attributes: str) -> ElementTree.Element:
        created = ElementTree.Element(tag, attributes)
        created.text = text
        return created

    @staticmethod
    def same_element(component: ElementTree.Element, element: ElementTree.Element) -> ElementTree.Element | None:
        """The element of a metainfo that says the same as a generated one, with its tag and its `type`, since an address of another type, such as the one of the bug tracker, says something else, and not the translation of one."""
        return next((own for own in component.findall(element.tag) if own.get("type") == element.get("type") and LinuxEntries.LANGUAGE not in own.attrib), None)

    @staticmethod
    def element_text(element: ElementTree.Element) -> str:
        """The text of an element and of the ones inside it, with one space between words."""
        return " ".join(" ".join(element.itertext()).split())

    def complete_metainfo(self, text: str, generated: list[ElementTree.Element], where: str) -> str:
        """Completes the `component` of an AppStream metainfo with the generated elements it lacks."""
        try:
            component = ElementTree.fromstring(text)
        except ElementTree.ParseError as error:
            line, column = error.position
            raise InvalidManifestError(f"The AppStream metainfo `{where}` is not valid XML. Check line {line}, column {column + 1}.", origin=where) from error
        if component.tag != "component":
            raise InvalidManifestError(f'The AppStream metainfo `{where}` must hold one "component" element.', origin=where)

        added = 0
        for element in generated:
            own = LinuxEntries.same_element(component, element)
            if own is None:
                component.insert(added, element)
                added += 1
                continue
            kept, given = LinuxEntries.element_text(own), LinuxEntries.element_text(element)
            if kept != given:
                self.warnings.append(f'The element "{element.tag}" of `{where}` keeps its value "{kept}", while "haylen.json" gives "{given}".')
        ElementTree.indent(component, "  ")
        return f'<?xml version="1.0" encoding="UTF-8"?>\n{ElementTree.tostring(component, encoding="unicode")}\n'
