import re

from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.model.resolved_value import ResolvedValue
from haylen.platforms.desktop.desktop_app import DesktopApp


class WindowsResources:
    """The resources of a Windows executable: the header that gives the resource script of the project the values of `haylen.json` for the version resource, whose four numbers are the three of the version and the build number."""

    # The version resource holds numbers of 16 bits.
    MAXIMUM_NUMBER = 65535
    # Windows 10 and 11 both count their versions as `10.0` with the number of their build.
    SYSTEM_VERSION = re.compile(r"10\.0\.\d+")
    HEADER = "resources/HaylenApp.h"

    @staticmethod
    def text(value: str) -> str:
        """Writes a value as a string of a resource script, where a quote doubles and a backslash starts an escape."""
        return '"' + value.replace("\\", "\\\\").replace('"', '""').replace("\n", "\\n") + '"'

    @staticmethod
    def numbers(app: DesktopApp, origin: str) -> list[int]:
        """The four numbers of the version of a Windows app, the three of its version and its build number, which the version resource and the MSIX package carry."""
        version = [*(int(part) for part in app.version.split(".")), 0, 0][:3]
        numbers = [*version, app.build]
        if max(numbers) > WindowsResources.MAXIMUM_NUMBER:
            raise InvalidManifestError(
                f'The version of a Windows app holds numbers up to {WindowsResources.MAXIMUM_NUMBER}, and the "version" "{app.version}" or the "build" "{app.build}" of `{origin}` goes past it.',
                origin=origin,
            )
        return numbers

    @staticmethod
    def check_minimum(minimum: ResolvedValue) -> str:
        """The oldest Windows of the app, which the installer and the MSIX package compare with the version that Windows gives itself."""
        version = str(minimum.value)
        if WindowsResources.SYSTEM_VERSION.fullmatch(version) is None:
            raise InvalidManifestError(
                f'The oldest Windows of the app is "{version}", from {minimum.origin}, and Windows 10 and 11 count their versions as "10.0" with the number of their build. Write it like "10.0.22000", the first Windows 11.'
            )
        return version

    @staticmethod
    def header(app: DesktopApp, origin: str) -> str:
        numbers = WindowsResources.numbers(app, origin)
        strings = {
            "NAME": app.name,
            "DESCRIPTION": app.description,
            "COMPANY": app.company,
            "COPYRIGHT": app.copyright,
            "EXECUTABLE": f"{app.executable}.exe",
            "VERSION": app.version,
        }
        lines = [
            "// The values of haylen.json for the resources of the executable, which the tooling writes.",
            *(f"#define HAYLEN_APP_{name} {WindowsResources.text(value)}" for name, value in strings.items()),
            f"#define HAYLEN_APP_VERSION_NUMBERS {', '.join(str(number) for number in numbers)}",
            "",
        ]
        return "\n".join(lines)
