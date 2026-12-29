import html
import re
import shutil
from dataclasses import dataclass
from pathlib import Path

from haylen.content.protected_release import ProtectedRelease
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.model.core_contributions import CoreContributions
from haylen.model.file_type import FileType
from haylen.model.resolved_project import ResolvedProject
from haylen.platforms.desktop.desktop_app import DesktopApp
from haylen.platforms.desktop.desktop_layout import DesktopLayout
from haylen.platforms.desktop.linux_entries import LinuxEntries


class DesktopLinks:
    """The links of the URL schemes and the files of the types that open a Windows or Linux app, which the `urlScheme` and `fileType` contributions of its plugins declare. Windows and Linux start a new process of the app for every link or file: Windows with the link after `--link` and the path of a file after `--file`, and Linux with either after `--link`, as a link or as the `file` URL of the file. The installer of Windows offers to start the app at its end and registers the schemes and the extensions, the desktop entry of Linux names the schemes and the MIME types, the package of Linux declares the types that the app owns to the MIME database, and a run of the installed app of the build folder registers them for the person, so links and files reach the app while it is being made."""

    SCRIPT = "installer.iss"
    MIME_PACKAGE = "resources/app.mime.xml"
    # The place of the path of the executable in the values of the registry, in a character that no path or name holds.
    PROGRAM = "\0"

    @dataclass(frozen=True)
    class Entry:
        """A value of the classes of the registry of Windows, with the flags of Inno Setup that remove it with the app."""

        key: str
        name: str
        value: str
        flags: str = ""

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    @staticmethod
    def schemes(project: ResolvedProject) -> tuple[str, ...]:
        return tuple(str(contribution.field("scheme")) for contribution in project.of_type(CoreContributions.URL_SCHEME))

    @staticmethod
    def mime_types(file_types: tuple[FileType, ...]) -> tuple[str, ...]:
        return tuple(dict.fromkeys(mime_type for file_type in file_types for mime_type in file_type.mime_types))

    @staticmethod
    def mime_package(file_types: tuple[FileType, ...]) -> str | None:
        """The package of the MIME database of the freedesktop specification that declares the types that the app owns with the patterns of their extensions, or nothing when the app owns none, since the database knows the types of the system and of other apps."""
        owned = [file_type for file_type in file_types if file_type.owned]
        if not owned:
            return None
        lines = ['<?xml version="1.0" encoding="UTF-8"?>', '<mime-info xmlns="http://www.freedesktop.org/standards/shared-mime-info">']
        for file_type in owned:
            for mime_type in file_type.mime_types:
                lines.append(f'  <mime-type type="{html.escape(mime_type)}">')
                lines.append(f"    <comment>{html.escape(file_type.name)}</comment>")
                lines += [f'    <glob pattern="*.{html.escape(extension)}"/>' for extension in file_type.extensions]
                lines.append("  </mime-type>")
        lines.append("</mime-info>")
        return "\n".join(lines) + "\n"

    @staticmethod
    def entry_program(executable: Path) -> str:
        """Writes the full path of a program for the key `Exec` of a desktop entry, in the quotes that a path with a space needs, with the escapes of a quoted argument and then those of a value."""
        quoted = re.sub(r'(["`$\\])', r"\\\1", str(executable)).replace("%", "%%")
        return LinuxEntries.entry_text(f'"{quoted}"')

    @staticmethod
    def inno_text(value: str) -> str:
        """Escapes a value of an Inno Setup script, whose strings double their quotes and whose braces start constants."""
        return value.replace('"', '""').replace("{", "{{")

    @staticmethod
    def registry(app: DesktopApp, schemes: tuple[str, ...], file_types: tuple[FileType, ...]) -> list[DesktopLinks.Entry]:
        """The entries of the classes of the registry that open the app from its links and files. Each type is a class named by its identifier, which every extension of the type offers among the apps that open it, and which becomes the default of the extensions of a type that the app owns."""
        classes = [(scheme, f"URL:{app.name}", "--link") for scheme in schemes]
        classes += [(file_type.identifier, file_type.name, "--file") for file_type in file_types]
        entries = []
        for name, title, option in classes:
            entries.append(DesktopLinks.Entry(name, "", title, "uninsdeletekey"))
            if option == "--link":
                entries.append(DesktopLinks.Entry(name, "URL Protocol", ""))
            entries.append(DesktopLinks.Entry(f"{name}\\DefaultIcon", "", f"{DesktopLinks.PROGRAM},0"))
            entries.append(DesktopLinks.Entry(f"{name}\\shell\\open\\command", "", f'"{DesktopLinks.PROGRAM}" {option} "%1"'))
        for file_type in file_types:
            for extension in file_type.extensions:
                entries.append(DesktopLinks.Entry(f".{extension}\\OpenWithProgids", file_type.identifier, "", "uninsdeletevalue"))
                if file_type.owned:
                    entries.append(DesktopLinks.Entry(f".{extension}", "", file_type.identifier, "uninsdeletevalue"))
        return entries

    @staticmethod
    def installer_script(app: DesktopApp, schemes: tuple[str, ...], file_types: tuple[FileType, ...]) -> str:
        """Writes what the installer of Windows adds to the script of CPack: the `[InstallDelete]` entries, which take the release of the version before out of the folder of the app, since a changed shard is a file of another name that no new file replaces, the `[Run]` entry that offers to start the app at the end, through the shell, since Windows shows the prompt of an app that asks for more rights only to the shell, and the `[Registry]` section, which registers the URL schemes and the types of files for the person, or for every user of an install for them, and removes them with the app."""
        program = f"{{app}}\\{app.launcher}.exe"
        name = re.sub(r"[%,|}]", lambda match: f"%{ord(match[0]):02x}", app.name).replace("&", "&&")
        lines = [
            "; The release of the version before, the start of the app at the end of the installer, and the URL schemes and the types of files of the plugins of the app, which the tooling writes.",
            "[InstallDelete]",
            *(f'Type: files; Name: "{{app}}\\app\\{pattern}"' for pattern in (*ProtectedRelease.MANIFESTS, f"*{ProtectedRelease.SHARD_SUFFIX}")),
            "[Run]",
            f'Filename: "{program}"; Description: "{{cm:LaunchProgram,{DesktopLinks.inno_text(name)}}}"; Flags: nowait postinstall skipifsilent shellexec',
        ]
        entries = DesktopLinks.registry(app, schemes, file_types)
        if entries:
            lines.append("[Registry]")
        for entry in entries:
            value = DesktopLinks.inno_text(entry.value).replace(DesktopLinks.PROGRAM, program)
            flags = f"; Flags: {entry.flags}" if entry.flags else ""
            lines.append(f'Root: HKA; Subkey: "Software\\Classes\\{entry.key}"; ValueType: string; ValueName: "{entry.name}"; ValueData: "{value}"{flags}')
        return "\n".join(lines) + "\n"

    def register_windows(self, app: DesktopApp, schemes: tuple[str, ...], file_types: tuple[FileType, ...], executable: Path) -> None:
        """Registers the URL schemes and the types of files among the classes of the registry of the person, pointing at the installed executable, with the entries of the installer."""
        import winreg

        self.announce((*schemes, *(file_type.identifier for file_type in file_types)), executable)
        for entry in DesktopLinks.registry(app, schemes, file_types):
            with winreg.CreateKey(winreg.HKEY_CURRENT_USER, f"Software\\Classes\\{entry.key}") as key:
                winreg.SetValueEx(key, entry.name, 0, winreg.REG_SZ, entry.value.replace(DesktopLinks.PROGRAM, str(executable)))

    def announce(self, handled: tuple[str, ...], executable: Path) -> None:
        if handled:
            shown = ", ".join(f'"{name}"' for name in handled)
            self.context.terminal.step(f"Registering the links and files of {shown} for `{Repository.shown(executable)}`")

    def register_linux(self, app: DesktopApp, schemes: tuple[str, ...], file_types: tuple[FileType, ...], layout: DesktopLayout) -> None:
        """Registers the URL schemes and the MIME types of the files with a desktop entry of the person in `~/.local/share/applications`, whose executable is the installed one, declares the types that the app owns to the MIME database of the person and makes the app the handler of each scheme and type with `xdg-mime`, as a package does once it installs."""
        mime_types = DesktopLinks.mime_types(file_types)
        if not schemes and not mime_types:
            return
        name = f"{app.identifier}.desktop"
        entry = LinuxEntries.replace_key((layout.folder / "share" / "applications" / name).read_text(encoding="utf-8"), "Exec", f"{DesktopLinks.entry_program(layout.executable)} --link %u")
        applications = Path.home() / ".local" / "share" / "applications"
        applications.mkdir(parents=True, exist_ok=True)
        self.announce((*schemes, *mime_types), layout.executable)
        target = applications / name
        if not target.is_file() or target.read_text(encoding="utf-8") != entry:
            target.write_text(entry, encoding="utf-8")
        if shutil.which("xdg-mime") is None:
            self.context.terminal.warning('The links and files reach the app once the desktop reads its entry, since "xdg-mime" is missing to make it their handler.')
            return
        package = layout.folder / "share" / "mime" / "packages" / f"{app.identifier}.xml"
        if package.is_file():
            self.context.process.run(["xdg-mime", "install", "--mode", "user", "--novendor", str(package)])
        for scheme in schemes:
            self.context.process.run(["xdg-mime", "default", name, f"x-scheme-handler/{scheme}"])
        for mime_type in mime_types:
            self.context.process.run(["xdg-mime", "default", name, mime_type])
