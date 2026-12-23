import html
import re
import shutil
from pathlib import Path

from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.model.core_contributions import CoreContributions
from haylen.model.file_type import FileType
from haylen.model.resolved_project import ResolvedProject
from haylen.platforms.desktop.desktop_app import DesktopApp
from haylen.platforms.desktop.linux_entries import LinuxEntries


class DesktopLinks:
    """The links of the URL schemes and the files of the types that open a Windows or Linux app, which the `urlScheme` and `fileType` contributions of its plugins declare. Windows and Linux start a new process of the app for every link or file: Windows with the link after `--link` and the path of a file after `--file`, and Linux with either after `--link`, as a link or as the `file` URL of the file. The installer of Windows registers the schemes and the extensions, the desktop entry of Linux names the schemes and the MIME types, the package of Linux declares the types that the app owns to the MIME database, and a run of the installed app of the build folder registers them for the person, so links and files reach the app while it is being made."""

    SCRIPT = "links.iss"
    MIME_PACKAGE = "resources/app.mime.xml"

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
    def installer_script(app: DesktopApp, schemes: tuple[str, ...], file_types: tuple[FileType, ...]) -> str:
        """Writes the `[Registry]` section of the installer of Windows, which registers the URL schemes and the types of files among the classes of the registry of the person, or of every user for an install for them, and removes them with the app. Each type is a class named by its identifier, which every extension of the type offers among the apps that open it, and which becomes the default of the extensions of a type that the app owns."""
        executable = f"{{app}}\\{DesktopLinks.inno_text(app.launcher)}.exe"
        lines = ["; The URL schemes and the types of files of the plugins of the app, which the installer registers with the app and the tooling writes.", "[Registry]"]
        for scheme in schemes:
            key = f"Software\\Classes\\{scheme}"
            lines += [
                f'Root: HKA; Subkey: "{key}"; ValueType: string; ValueName: ""; ValueData: "URL:{DesktopLinks.inno_text(app.name)}"; Flags: uninsdeletekey',
                f'Root: HKA; Subkey: "{key}"; ValueType: string; ValueName: "URL Protocol"; ValueData: ""',
                f'Root: HKA; Subkey: "{key}\\DefaultIcon"; ValueType: string; ValueName: ""; ValueData: "{executable},0"',
                f'Root: HKA; Subkey: "{key}\\shell\\open\\command"; ValueType: string; ValueName: ""; ValueData: """{executable}"" --link ""%1"""',
            ]
        for file_type in file_types:
            key = f"Software\\Classes\\{file_type.identifier}"
            lines += [
                f'Root: HKA; Subkey: "{key}"; ValueType: string; ValueName: ""; ValueData: "{DesktopLinks.inno_text(file_type.name)}"; Flags: uninsdeletekey',
                f'Root: HKA; Subkey: "{key}\\DefaultIcon"; ValueType: string; ValueName: ""; ValueData: "{executable},0"',
                f'Root: HKA; Subkey: "{key}\\shell\\open\\command"; ValueType: string; ValueName: ""; ValueData: """{executable}"" --file ""%1"""',
            ]
            for extension in file_type.extensions:
                extension_key = f"Software\\Classes\\.{extension}"
                lines.append(f'Root: HKA; Subkey: "{extension_key}\\OpenWithProgids"; ValueType: string; ValueName: "{file_type.identifier}"; ValueData: ""; Flags: uninsdeletevalue')
                if file_type.owned:
                    lines.append(f'Root: HKA; Subkey: "{extension_key}"; ValueType: string; ValueName: ""; ValueData: "{file_type.identifier}"; Flags: uninsdeletevalue')
        return "\n".join(lines) + "\n"

    def register_windows(self, app: DesktopApp, schemes: tuple[str, ...], file_types: tuple[FileType, ...], executable: Path) -> None:
        """Registers the URL schemes and the types of files among the classes of the registry of the person, pointing at the installed executable as the installer does."""
        import winreg

        for scheme in schemes:
            self.context.terminal.step(f'Registering the links of "{scheme}" for `{Repository.shown(executable)}`')
            with winreg.CreateKey(winreg.HKEY_CURRENT_USER, f"Software\\Classes\\{scheme}") as key:
                winreg.SetValueEx(key, "", 0, winreg.REG_SZ, f"URL:{app.name}")
                winreg.SetValueEx(key, "URL Protocol", 0, winreg.REG_SZ, "")
            with winreg.CreateKey(winreg.HKEY_CURRENT_USER, f"Software\\Classes\\{scheme}\\shell\\open\\command") as key:
                winreg.SetValueEx(key, "", 0, winreg.REG_SZ, f'"{executable}" --link "%1"')
        for file_type in file_types:
            self.context.terminal.step(f'Registering the files of "{file_type.identifier}" for `{Repository.shown(executable)}`')
            with winreg.CreateKey(winreg.HKEY_CURRENT_USER, f"Software\\Classes\\{file_type.identifier}") as key:
                winreg.SetValueEx(key, "", 0, winreg.REG_SZ, file_type.name)
            with winreg.CreateKey(winreg.HKEY_CURRENT_USER, f"Software\\Classes\\{file_type.identifier}\\shell\\open\\command") as key:
                winreg.SetValueEx(key, "", 0, winreg.REG_SZ, f'"{executable}" --file "%1"')
            for extension in file_type.extensions:
                with winreg.CreateKey(winreg.HKEY_CURRENT_USER, f"Software\\Classes\\.{extension}\\OpenWithProgids") as key:
                    winreg.SetValueEx(key, file_type.identifier, 0, winreg.REG_SZ, "")

    def register_linux(self, app: DesktopApp, schemes: tuple[str, ...], file_types: tuple[FileType, ...], installed: Path) -> None:
        """Registers the URL schemes and the MIME types of the files with a desktop entry of the person in `~/.local/share/applications`, whose executable is the installed one, declares the types that the app owns to the MIME database of the person and makes the app the handler of each scheme and type with `xdg-mime`, as a package does once it installs."""
        mime_types = DesktopLinks.mime_types(file_types)
        if not schemes and not mime_types:
            return
        name = f"{app.identifier}.desktop"
        executable = installed / "bin" / app.executable
        entry = (installed / "share" / "applications" / name).read_text(encoding="utf-8")
        entry = re.sub(r"^Exec=.*$", lambda _: f"Exec={DesktopLinks.entry_program(executable)} --link %u", entry, flags=re.MULTILINE)
        applications = Path.home() / ".local" / "share" / "applications"
        applications.mkdir(parents=True, exist_ok=True)
        shown = ", ".join(f'"{handled}"' for handled in (*schemes, *mime_types))
        self.context.terminal.step(f"Registering the links and files of {shown} for `{Repository.shown(executable)}`")
        target = applications / name
        if not target.is_file() or target.read_text(encoding="utf-8") != entry:
            target.write_text(entry, encoding="utf-8")
        if shutil.which("xdg-mime") is None:
            self.context.terminal.warning('The links and files reach the app once the desktop reads its entry, since "xdg-mime" is missing to make it their handler.')
            return
        package = installed / "share" / "mime" / "packages" / f"{app.identifier}.xml"
        if package.is_file():
            self.context.process.run(["xdg-mime", "install", "--mode", "user", "--novendor", str(package)])
        for scheme in schemes:
            self.context.process.run(["xdg-mime", "default", name, f"x-scheme-handler/{scheme}"])
        for mime_type in mime_types:
            self.context.process.run(["xdg-mime", "default", name, mime_type])
