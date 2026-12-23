import json
import re
import tomllib
from pathlib import PurePosixPath

import pytest

from haylen.core.repository import Repository
from tests.support.tracked_files import TrackedFiles


class DependenciesTest:
    """The dependencies of the engine are pinned and kept in one place: every package that CPM downloads carries the SHA-256 hash of its archive, nlohmann/json resolves before Varn so the build holds one copy of it, every patch of a dependency is documented and keys the source cache of its package, the convex decomposition stays in the content tool, the user interface of the engine depends on no library of immediate GUIs, the public headers include no header of a third party beyond the ones that the API of the engine is made of, the Android projects take the versions of the Android Gradle plugin and of Kotlin from one catalog, and no sample, template or plugin of the repository brings a library, SDK or script of a third party besides APIs of Android at an exact version: the AndroidX libraries of Google and, in the plugin of the watch of the smart home sample alone, the Data Layer of Wear OS."""

    DEPENDENCIES = Repository.ENGINE / "cmake" / "haylen-dependencies.cmake"
    PATCHES = Repository.ENGINE / "cmake" / "patches"
    PATCH_DOCS = ("docs/tools/build.md", "docs/tools/distribution.md")
    PACKAGE = re.compile(r"\bCPMAddPackage\s*\(")
    VARIABLE = re.compile(r"^\s*set\((\w+) ([0-9a-f]{64})\)$", re.MULTILINE)
    # The files of the native parts of plugins that could fetch code while they build or run.
    PLUGIN_SUFFIXES = (".cmake", ".html", ".java", ".js", ".kt", ".mjs", ".swift")
    # The contributions that bring code from outside the repository into an app.
    THIRD_PARTY_CONTRIBUTIONS = frozenset({"android.gradlePlugin", "android.mavenRepository", "apple.swiftPackage", "helperExecutable", "productLibrary"})
    # An AndroidX library of Google, which the Android module of a local plugin of a sample takes at an exact version, as every dependency is pinned.
    ANDROIDX = re.compile(r"androidx\.[a-z0-9.]+:[a-z0-9-]+:[0-9]+(?:\.[0-9]+)*(?:-[a-z]+[0-9]+)?")
    # The Data Layer of Wear OS, the API of Android between a watch and its phone, which Google ships only in this library, and the one plugin that takes it.
    WEAR_DATA_LAYER = re.compile(r"com\.google\.android\.gms:play-services-wearable:[0-9]+(?:\.[0-9]+)*")
    WEAR_PLUGIN = "samples/apps/smart-home/plugins/home-watch/"
    GRADLE_DEPENDENCY = re.compile(r"""\b(?:implementation|api|compileOnly|runtimeOnly|testImplementation|androidTestImplementation|ksp|kapt|classpath)\s*\(\s*["']([^"']+)["']""")
    # The user interface of the engine draws through a backend of its own, and an immediate GUI reaches an app only through a plugin.
    IMMEDIATE_GUI = re.compile(rb"imgui", re.IGNORECASE)
    PUBLIC_INCLUDE = re.compile(r'^\s*#\s*(?:include|import)\s*[<"]([^>"]+)[>"]', re.MULTILINE)
    # The headers of third parties that the public headers include: the C headers of fixed-width types, nlohmann/json and the data view of Varn, which are part of the API of the engine.
    PUBLIC_THIRD_PARTY = frozenset({"stdbool.h", "stddef.h", "stdint.h", "nlohmann/json.hpp", "varn/dataview/DataView.h"})
    # The headers of the native parts of plugins on Apple platforms also include the frameworks of Apple and the data view of Varn for Objective-C.
    APPLE_HEADERS = "engine/include/haylen/platform/apple/"
    # The catalog that holds the versions of the Android Gradle plugin and of Kotlin, and the files that could write a copy of one.
    ANDROID_CATALOG = "engine/platform/android/gradle/libs.versions.toml"
    BUILD_SUFFIXES = (".kts", ".gradle", ".py", ".toml", ".yml", ".properties")
    APPLE_THIRD_PARTY = frozenset(
        {"AppKit/AppKit.h", "CompositorServices/CompositorServices.h", "CoreVideo/CoreVideo.h", "Foundation/Foundation.h", "simd/simd.h", "TargetConditionals.h", "UIKit/UIKit.h", "VarnDataView.h"}
    )
    DOWNLOADS = re.compile(
        r"\b(?:CPMAddPackage|FetchContent_Declare|ExternalProject_Add|file\s*\(\s*DOWNLOAD)\b|\bimport\b[^;\n]*['\"]https?://|<script[^>]+src=['\"]https?://|\bimportScripts\s*\(\s*['\"]https?://"
    )

    @staticmethod
    def packages(text: str) -> list[tuple[str, str]]:
        """The name and the arguments of every package that a CMake file adds with CPM."""
        found = []
        for match in DependenciesTest.PACKAGE.finditer(text):
            depth = 1
            end = match.end()
            while depth and end < len(text):
                depth += {"(": 1, ")": -1}.get(text[end], 0)
                end += 1
            arguments = text[match.end() : end - 1]
            name = re.search(r"\bNAME\s+(\S+)", arguments)
            found.append((name.group(1) if name else "", arguments))
        return found

    @staticmethod
    def unpinned(text: str) -> list[str]:
        """The packages of a CMake file that download without the SHA-256 hash of their archive, by name. A package of a folder on the machine downloads nothing."""
        hashes = dict(DependenciesTest.VARIABLE.findall(text))
        wrong = []
        for name, arguments in DependenciesTest.packages(text):
            if "SOURCE_DIR" in arguments:
                continue
            pinned = re.search(r"\bURL_HASH\s+SHA256=(?:([0-9a-f]{64})|\$\{(\w+)\})(?=\s)", arguments + "\n")
            if not pinned or (pinned.group(2) and pinned.group(2) not in hashes) or re.search(r"\bGIT_(?:TAG|REPOSITORY)\b|\bGITHUB_REPOSITORY\b", arguments):
                wrong.append(name)
        return wrong

    def test_every_package_carries_the_hash_of_its_archive(self):
        assert DependenciesTest.unpinned("CPMAddPackage(\n  NAME a\n  URL x\n  URL_HASH SHA256=" + "a" * 64 + "\n)") == []
        assert DependenciesTest.unpinned("CPMAddPackage(\n  NAME b\n  GIT_TAG main\n  URL_HASH SHA256=" + "a" * 64 + "\n)") == ["b"]
        assert DependenciesTest.unpinned("CPMAddPackage(\n  NAME c\n  URL x\n  URL_HASH SHA256=${c_hash}\n)") == ["c"]
        assert DependenciesTest.unpinned('CPMAddPackage(NAME d URL "x" OPTIONS "A ON")') == ["d"]
        assert DependenciesTest.unpinned('CPMAddPackage(NAME haylen SOURCE_DIR "${engine}")') == []
        unpinned = []
        for name in TrackedFiles.names("*CMakeLists.txt", "*.cmake"):
            unpinned += [f"{name}: {package}" for package in DependenciesTest.unpinned((Repository.ROOT / name).read_text(encoding="utf-8"))]
        assert unpinned == []

    def test_nlohmann_json_resolves_before_varn(self):
        names = [name for name, _ in DependenciesTest.packages(DependenciesTest.DEPENDENCIES.read_text(encoding="utf-8"))]
        assert "nlohmann_json" in names and "varn" in names
        assert names.index("nlohmann_json") < names.index("varn")

    def test_every_patch_is_documented_and_keys_its_package(self):
        text = DependenciesTest.DEPENDENCIES.read_text(encoding="utf-8")
        docs = "".join((Repository.ROOT / page).read_text(encoding="utf-8") for page in DependenciesTest.PATCH_DOCS)
        patches = sorted(path.name for path in DependenciesTest.PATCHES.glob("*.patch"))
        assert patches
        assert [patch for patch in patches if f"patches/{patch}" not in text] == []
        assert [patch for patch in patches if patch not in docs] == []

        unkeyed = []
        for name, arguments in DependenciesTest.packages(text):
            listed = re.search(r"\bPATCHES\s+\$\{(\w+)_patches\}", arguments)
            if "PATCHES" not in arguments:
                continue
            prefix = listed.group(1) if listed else ""
            keyed = re.search(rf"haylen_patched_package_key\({prefix}_cache_key \$\{{{prefix}_hash\}} \$\{{{prefix}_patches\}}\)", text)
            if not listed or not keyed or f"CUSTOM_CACHE_KEY ${{{prefix}_cache_key}}" not in arguments or f"SHA256=${{{prefix}_hash}}" not in arguments:
                unkeyed.append(name)
        assert unkeyed == []

    @pytest.mark.parametrize(
        ("header", "target", "sources"),
        [
            ("VHACD.h", "haylen-vhacd", ["CollisionBaker.cpp", "VhacdImplementation.cpp"]),
            ("<exr.h>", "haylen-tinyexr", ["ExrConverter.cpp"]),
            ("<basisu_comp.h>", "haylen-basis-encoder", ["BasisEncoder.cpp"]),
            ("<astcenc.h>", "haylen-astc-encoder", ["AstcEncoder.cpp"]),
        ],
    )
    def test_the_libraries_that_prepare_assets_stay_in_the_model_tool(self, header, target, sources):
        """V-HACD, TinyEXR and the encoders of Basis Universal and of ASTC prepare the models and textures of apps for the model tool alone, so only its sources include them, only its library links them and no app carries them."""
        including = [name for name in TrackedFiles.names("engine") if PurePosixPath(name).suffix in (".cpp", ".hpp") and header in (Repository.ROOT / name).read_text(encoding="utf-8")]
        assert including == [f"engine/tools/model/{source}" for source in sources]
        linking = [name for name in TrackedFiles.names("*CMakeLists.txt", "*.cmake") if target in (Repository.ROOT / name).read_text(encoding="utf-8")]
        assert linking == ["engine/tools/model/CMakeLists.txt"]

    def test_no_file_of_the_engine_names_a_library_of_immediate_guis(self):
        naming = [name for name in TrackedFiles.names("engine") if DependenciesTest.IMMEDIATE_GUI.search((Repository.ROOT / name).read_bytes())]
        assert naming == []

    @staticmethod
    def foreign_includes(name: str, text: str) -> list[str]:
        """The headers of third parties that a public header includes beyond the ones that the API of the engine is made of, where a name without a folder or an extension is a header of the C++ standard library."""
        allowed = DependenciesTest.PUBLIC_THIRD_PARTY | (DependenciesTest.APPLE_THIRD_PARTY if name.startswith(DependenciesTest.APPLE_HEADERS) else frozenset())
        included = DependenciesTest.PUBLIC_INCLUDE.findall(text)
        return [header for header in included if not header.startswith("haylen/") and ("/" in header or "." in header) and header not in allowed]

    def test_the_public_headers_include_only_the_third_parties_of_the_api(self):
        including = []
        for name in TrackedFiles.names("engine/include"):
            if PurePosixPath(name).suffix in (".h", ".hpp"):
                including += [f"{name}: {header}" for header in DependenciesTest.foreign_includes(name, (Repository.ROOT / name).read_text(encoding="utf-8"))]
        assert including == []

    def test_the_scan_finds_a_public_header_that_includes_a_third_party(self):
        assert DependenciesTest.foreign_includes("engine/include/haylen/ui/Gui.hpp", "#include <SDL3/SDL.h>\n#include <vector>\n") == ["SDL3/SDL.h"]
        assert DependenciesTest.foreign_includes("engine/include/haylen/ui/Gui.hpp", "#import <UIKit/UIKit.h>\n") == ["UIKit/UIKit.h"]
        assert DependenciesTest.foreign_includes("engine/include/haylen/platform/apple/HaylenPlugin.h", "#import <UIKit/UIKit.h>\n") == []

    @staticmethod
    def is_platform(name: str, coordinates: str) -> bool:
        """Whether a Gradle dependency of the file is a library of the engine, or an API of Android at an exact version that the file may take."""
        if coordinates.startswith("dev.haylen:") or DependenciesTest.ANDROIDX.fullmatch(coordinates):
            return True
        return name.startswith(DependenciesTest.WEAR_PLUGIN) and DependenciesTest.WEAR_DATA_LAYER.fullmatch(coordinates) is not None

    def test_the_android_gradle_plugin_and_kotlin_have_their_versions_in_one_catalog(self):
        versions = tomllib.loads((Repository.ROOT / DependenciesTest.ANDROID_CATALOG).read_text(encoding="utf-8"))["versions"]
        pinned = [re.compile(rf"""["':]{re.escape(versions[name])}["']""") for name in ("androidGradlePlugin", "kotlin")]
        assert pinned[1].search('classpath("org.jetbrains.kotlin:kotlin-gradle-plugin:' + versions["kotlin"] + '")')
        copies = []
        for name in TrackedFiles.names():
            if name == DependenciesTest.ANDROID_CATALOG or not name.endswith(DependenciesTest.BUILD_SUFFIXES):
                continue
            text = (Repository.ROOT / name).read_text(encoding="utf-8", errors="replace")
            copies += [name for pattern in pinned if pattern.search(text)]
        assert copies == []

    @pytest.mark.parametrize(
        ("folder", "coordinates", "allowed"),
        [
            ("samples/apps/car-dashboard/plugins/car/", "androidx.car.app:app:1.7.0", True),
            ("samples/apps/car-dashboard/plugins/car/", "androidx.car.app:app:1.+", False),
            ("samples/apps/car-dashboard/plugins/car/", "androidx.car.app:app", False),
            ("samples/apps/car-dashboard/plugins/car/", "com.example:sdk:1.0.0", False),
            (WEAR_PLUGIN, "com.google.android.gms:play-services-wearable:19.0.0", True),
            (WEAR_PLUGIN, "com.google.android.gms:play-services-wearable:19.+", False),
            (WEAR_PLUGIN, "com.google.android.gms:play-services-maps:19.0.0", False),
            ("samples/apps/car-dashboard/plugins/car/", "com.google.android.gms:play-services-wearable:19.0.0", False),
        ],
    )
    def test_only_apis_of_android_at_an_exact_version_count_as_the_platform(self, folder, coordinates, allowed):
        assert DependenciesTest.is_platform(f"{folder}android/build.gradle.kts", coordinates) is allowed

    def test_no_sample_template_or_plugin_brings_code_of_a_third_party(self):
        bringing = []
        for name in TrackedFiles.names("samples", "templates"):
            path = PurePosixPath(name)
            text = (Repository.ROOT / name).read_text(encoding="utf-8", errors="replace")
            if path.name == "plugin.json":
                types = {contribution.get("type") for contribution in json.loads(text).get("contributions", [])}
                bringing += [f"{name}: {kind}" for kind in sorted(types & DependenciesTest.THIRD_PARTY_CONTRIBUTIONS)]
            elif path.name.endswith((".gradle.kts", ".gradle")):
                bringing += [f"{name}: {coordinates}" for coordinates in DependenciesTest.GRADLE_DEPENDENCY.findall(text) if not DependenciesTest.is_platform(name, coordinates)]
            elif "plugins" in path.parts and (path.suffix in DependenciesTest.PLUGIN_SUFFIXES or path.name == "CMakeLists.txt"):
                found = DependenciesTest.DOWNLOADS.search(text)
                if found:
                    bringing.append(f"{name}: {found.group(0)}")
        assert bringing == []
