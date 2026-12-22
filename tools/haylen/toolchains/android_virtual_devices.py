from dataclasses import dataclass
from pathlib import Path

from haylen.core.host import Host
from haylen.toolchains.android_sdk import AndroidSdk


class AndroidVirtualDevices:
    """The virtual devices of the Android emulator that Android Studio created on this machine and the desktop head unit of the Android SDK, read from their files alone, so listing them starts and reaches nothing. Each virtual device lies in the folder that `ANDROID_AVD_HOME` names, or in `avd` of the folder that `ANDROID_USER_HOME` names, or in `.android/avd` of the home folder, as a `<name>.ini` that names its folder, whose `config.ini` holds its name for people, its ABI and its system image, and the system image holds the version of Android in its `build.prop`."""

    @dataclass(frozen=True)
    class Entry:
        """A virtual device: the name that the emulator takes, the name for people, its ABI and the version of Android of its system image, empty when the image is not installed."""

        name: str
        display_name: str
        abi: str
        version: str

    # The desktop head unit of the Android SDK, which shows the car display of Android Auto from a connected phone, with the file of its version.
    HEAD_UNIT = Path("extras") / "google" / "auto"
    HEAD_UNIT_PROGRAM = "desktop-head-unit"
    PROPERTIES = "source.properties"

    def __init__(self, sdk: AndroidSdk) -> None:
        self.sdk = sdk

    @property
    def folder(self) -> Path:
        """The folder of the virtual devices of this machine."""
        environment = self.sdk.environment
        if environment.get("ANDROID_AVD_HOME"):
            return Path(environment["ANDROID_AVD_HOME"])
        if environment.get("ANDROID_USER_HOME"):
            return Path(environment["ANDROID_USER_HOME"]) / "avd"
        return Path(environment.get("HOME", str(Path.home()))) / ".android" / "avd"

    @staticmethod
    def values(path: Path) -> dict[str, str]:
        """The keys and values of a file of `key=value` lines, which the emulator, its system images and the packages of the SDK write."""
        if not path.is_file():
            return {}
        pairs = (line.split("=", 1) for line in path.read_text(encoding="utf-8", errors="replace").splitlines() if "=" in line and not line.startswith("#"))
        return {key.strip(): value.strip() for key, value in pairs}

    def entries(self) -> tuple[AndroidVirtualDevices.Entry, ...]:
        """Every virtual device whose folder holds its configuration, by its name."""
        found = []
        folder = self.folder
        for description in sorted(folder.glob("*.ini")) if folder.is_dir() else ():
            path = AndroidVirtualDevices.values(description).get("path")
            config = AndroidVirtualDevices.values(Path(path) / "config.ini") if path else {}
            if not config:
                continue
            image = config.get("image.sysdir.1", "")
            version = AndroidVirtualDevices.values(self.sdk.folder / image / "build.prop").get("ro.build.version.release", "") if image and self.sdk.find() else ""
            found.append(AndroidVirtualDevices.Entry(description.stem, config.get("avd.ini.displayname", description.stem), config.get("abi.type", ""), version))
        return tuple(found)

    def entry(self, name: str) -> AndroidVirtualDevices.Entry | None:
        return next((entry for entry in self.entries() if entry.name == name), None)

    def head_unit_version(self) -> str | None:
        """The version of the desktop head unit of the Android SDK, or none when the SDK lacks it."""
        root = self.sdk.find()
        if root is None or not (root / AndroidVirtualDevices.HEAD_UNIT / Host.executable(AndroidVirtualDevices.HEAD_UNIT_PROGRAM)).is_file():
            return None
        return AndroidVirtualDevices.values(root / AndroidVirtualDevices.HEAD_UNIT / AndroidVirtualDevices.PROPERTIES).get("Pkg.Revision", "")
