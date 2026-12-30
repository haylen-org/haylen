import json
from collections.abc import Mapping
from dataclasses import dataclass
from pathlib import Path
from typing import ClassVar

from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.model.configuration import Configuration
from haylen.native.prefix_maps import PrefixMaps


class AppleBuildSettings:
    """Joins the build settings of the app target: the settings of the backend, and the `buildSettings` of the `apple` section of `haylen.json` over them. Every setting is the choice of the app, apart from the settings whose values another owner settles, such as the architectures of the command, the oldest system version or the identity of `haylen.json`. Such a setting takes a value of the app that repeats the value of its owner, and a value that contradicts it stops the preparation with both owners named. The flags of `OTHER_CFLAGS` and `OTHER_LDFLAGS` and the conditions of `SWIFT_ACTIVE_COMPILATION_CONDITIONS` of the app join those of the backend and the SDK, and the settings of every configuration hold in the Release configuration too, whose apps ship without symbols. The settings of the command line of xcodebuild keep the folders of the machine out of every compile."""

    @dataclass(frozen=True)
    class Owned:
        """A setting that another owner settles: its value, the owner, and whether the values are lists of words whose order does not matter, separated by spaces or commas."""

        value: str
        owner: str
        words: bool = False

    KEY = "platforms.apple.buildSettings"
    JOINED = ("OTHER_CFLAGS", "OTHER_LDFLAGS", "SWIFT_ACTIVE_COMPILATION_CONDITIONS")
    # The settings that keep the folders of the machine out of the Swift modules that the dSYM of a release carries for the debugger, which the command line of xcodebuild gives every target, the Swift packages of the plugins included: a module keeps neither the search paths and options of its compile nor the files of the modules that Xcode builds explicitly for it, whose folders no option of the Swift compiler maps, and the Objective-C code describes its types itself instead of pointing at the modules of Clang in the derived data.
    MODULES: ClassVar[dict[str, str]] = {"SWIFT_SERIALIZE_DEBUGGING_OPTIONS": "NO", "SWIFT_ENABLE_EXPLICIT_MODULES": "NO", "CLANG_ENABLE_MODULE_DEBUGGING": "NO"}
    # The option that keeps the Swift compiler from pointing the debug information at the modules of Clang in the derived data, which no device and no crash report has.
    WITHOUT_CLANG_MODULES = ("-Xfrontend", "-no-clang-module-breadcrumbs")
    # The settings of the Release configuration: a release ships without symbols, which stay in a dSYM next to the app for crash reports, and strips the app as it builds, so a release that runs is the one that ships.
    # The engine and its dependencies hold sources of one name, such as two `Path.cpp`, whose objects the deterministic mode of the linker gives one name and one time, so `dsymutil` would leave the lines of all of them out of the dSYM. Without that mode the linker gives each one a time of its own.
    RELEASE: ClassVar[dict[str, str]] = {
        "DEBUG_INFORMATION_FORMAT": "dwarf-with-dsym",
        "DEPLOYMENT_POSTPROCESSING": "YES",
        "LD_DETERMINISTIC_MODE": "NO",
        "STRIP_INSTALLED_PRODUCT": "YES",
        "STRIP_STYLE": "all",
        **MODULES,
    }
    RELEASE_OWNER = "the Release configuration, whose apps ship without symbols and without the folders of the machine,"

    @staticmethod
    def text(value: object) -> str:
        """The value of a setting as Xcode reads it, with `YES` and `NO` for booleans."""
        if isinstance(value, bool):
            return "YES" if value else "NO"
        return str(value)

    @staticmethod
    def agrees(given: object, owned: AppleBuildSettings.Owned) -> bool:
        text = AppleBuildSettings.text(given)
        if owned.words:
            return set(text.replace(",", " ").split()) == set(owned.value.replace(",", " ").split())
        return text == owned.value

    @staticmethod
    def join(base: Mapping[str, object], owned: Mapping[str, AppleBuildSettings.Owned], given: Mapping[str, object], origin: str) -> dict[str, object]:
        """Returns the settings of the app target, or fails with every setting of the app that contradicts its owner."""
        problems = []
        for name, value in given.items():
            settled = owned.get(name)
            if settled is not None and not AppleBuildSettings.agrees(value, settled):
                problems.append(f'The key "{AppleBuildSettings.KEY}.{name}" is {json.dumps(value)}, while {settled.owner} gives {json.dumps(settled.value)}.')
            required = AppleBuildSettings.RELEASE.get(name)
            if required is not None and AppleBuildSettings.text(value) != required:
                problems.append(f'The key "{AppleBuildSettings.KEY}.{name}" is {json.dumps(value)}, while {AppleBuildSettings.RELEASE_OWNER} gives {json.dumps(required)}.')
        if problems:
            lines = "\n".join(f"  {problem}" for problem in problems)
            raise InvalidManifestError(f"The build settings of `{origin}` contradict the values of other owners. Remove the keys, or make them agree:\n{lines}", origin=origin)

        settings = {**base, **{name: value for name, value in given.items() if name not in AppleBuildSettings.JOINED}}
        for name in AppleBuildSettings.JOINED:
            if name in given:
                flags = given[name] if isinstance(given[name], list) else [given[name]]
                settings[name] = [*(base.get(name) or ["$(inherited)"]), *flags]
        return settings

    @staticmethod
    def machine(maps: PrefixMaps, compile_folder: Path, configuration: Configuration) -> list[str]:
        """The settings of the command line that keep the folders of the machine out of every compile of Xcode, the targets of the project and the Swift packages of the plugins alike, which only the command line reaches: the maps, after the flags that the targets give themselves through `$(inherited)`, and in Release the settings of the modules that the debug information reads. Xcode splits a setting at every space that no quotes hold, so each flag keeps its quotes."""
        clang = " ".join(f'"{flag}"' for flag in maps.clang(compile_folder))
        release = configuration is Configuration.RELEASE
        swift = " ".join(f'"{flag}"' for flag in [*maps.swift(), *(AppleBuildSettings.WITHOUT_CLANG_MODULES if release else ())])
        settings = [f"OTHER_CFLAGS=$(inherited) {clang}", f"OTHER_SWIFT_FLAGS=$(inherited) {swift}"]
        if release:
            settings += [f"{name}={value}" for name, value in AppleBuildSettings.MODULES.items()]
        return settings
