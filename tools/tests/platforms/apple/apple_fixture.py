import json
import plistlib
import shutil
from pathlib import Path
from typing import ClassVar

import pytest

from haylen.core.repository import Repository
from haylen.extensions.backend_registry import BackendRegistry
from haylen.model.app_manifest import AppManifest
from haylen.model.configuration import Configuration
from haylen.model.prepared_project import PreparedProject
from haylen.model.product_folders import ProductFolders
from haylen.model.product_request import ProductRequest
from haylen.model.resolved_product import ResolvedProduct
from haylen.model.sdk_license import SdkLicense
from haylen.model.sdk_manifest import SdkManifest
from haylen.model.sdk_slice import SdkSlice
from haylen.platforms.apple.apple_backend import AppleBackend
from haylen.platforms.apple.apple_platform import ApplePlatform
from haylen.platforms.apple.apple_port import ApplePort
from haylen.platforms.apple.apple_project import AppleProject
from haylen.platforms.apple.apple_sdk_files import AppleSdkFiles
from haylen.resolution.plugin_lock import PluginLock
from haylen.resolution.plugin_resolver import PluginResolver
from haylen.resolution.plugin_source import PluginSource
from haylen.resolution.project_resolver import ProjectResolver
from haylen.sdk.sdk_selector import SdkSelector
from haylen.toolchains.xcodegen import XcodeGen
from tests.support.native_binaries import NativeBinaries
from tests.support.recorded_commands import RecordedCommands
from tests.support.sdk_licenses import SdkLicenses
from tests.support.tooling_fixture import ToolingFixture


class AppleFixture:
    """Apps, plugins and an installed Apple SDK in a temporary folder for the tests of the Apple backend: an SDK with a slice of every Apple target, whose frameworks are empty folders, a registry with the Apple backend and its engine port, and a context whose native tools never run, so a preparation writes its project and records the commands of XcodeGen and CMake."""

    FRAMEWORKS: ClassVar[dict[str, list[str]]] = {
        "iOS": ["UIKit.framework", "Metal.framework"],
        "macCatalyst": ["UIKit.framework", "Metal.framework", "IOKit.framework"],
        "tvOS": ["UIKit.framework", "Metal.framework"],
        "visionOS": ["UIKit.framework", "Metal.framework"],
        "macOS": ["Cocoa.framework", "Metal.framework"],
    }
    XCODEGEN = Path("/tools/xcodegen")
    COMPILE_OPTIONS: ClassVar[list[str]] = ["-ffp-contract=off"]

    ARM64 = 0x0100000C
    X86_64 = 0x01000007
    IOS_SIMULATOR = 7
    # The file type of a Mach-O object, which a static archive holds.
    OBJECT = 1

    @staticmethod
    def xcframework(folder: Path, dynamic: bool, platform: int = IOS_SIMULATOR) -> None:
        """An xcframework with a framework of the iOS simulator, whose binary holds arm64 and x86_64 as a dynamic library or a static archive."""
        slice_folder = folder / "ios-arm64_x86_64-simulator" / "Vendor.framework"
        slice_folder.mkdir(parents=True)
        cpus = [AppleFixture.ARM64, AppleFixture.X86_64]
        if dynamic:
            binary = NativeBinaries.macho(cpus, platform=platform)
        else:
            binary = NativeBinaries.archive([(f"{index}.o", NativeBinaries.macho([cpu], platform=platform, filetype=AppleFixture.OBJECT)) for index, cpu in enumerate(cpus)])
        (slice_folder / "Vendor").write_bytes(binary)
        library = {"SupportedPlatform": "ios", "SupportedPlatformVariant": "simulator", "LibraryIdentifier": "ios-arm64_x86_64-simulator", "LibraryPath": "Vendor.framework"}
        (folder / "Info.plist").write_bytes(plistlib.dumps({"AvailableLibraries": [library]}))

    def __init__(self, folder: Path, monkeypatch: pytest.MonkeyPatch, environment: dict[str, str] | None = None) -> None:
        monkeypatch.setattr(Repository, "APPS", folder / "apps")
        monkeypatch.setattr(XcodeGen, "path", staticmethod(lambda context: AppleFixture.XCODEGEN))
        self.folder = folder
        self.tooling = ToolingFixture(folder)
        self.recorded = RecordedCommands(folder, environment)
        self.context = self.recorded.context
        self.context.process.run = self.run
        self.registry = BackendRegistry(self.context, [("apple", lambda: AppleBackend)], [("apple", lambda: ApplePort)])
        self.backend = AppleBackend(self.context)
        self.sdk = self.apple_sdk()
        self.archives: tuple[str, ...] = ()

    def run(self, command: list[object], **options: object) -> None:
        """Records a command, and writes the project that XcodeGen generates, so a preparation finds it the next time, and the static libraries that `archives` names where a CMake project puts them."""
        self.recorded.run(command, **options)
        parts = [str(part) for part in command]
        if parts[0] == str(AppleFixture.XCODEGEN):
            project = Path(parts[parts.index("--project") + 1]) / AppleProject.XCODE_PROJECT
            project.mkdir(parents=True, exist_ok=True)
            (project / "project.pbxproj").write_text("// The project.\n", encoding="utf-8")
        output = next((part.partition("=")[2] for part in parts if part.startswith("-DCMAKE_ARCHIVE_OUTPUT_DIRECTORY=")), None)
        for name in self.archives if output else ():
            Path(output).mkdir(parents=True, exist_ok=True)
            (Path(output) / name).write_bytes(b"!<arch>\n")

    def apple_sdk(self) -> SdkManifest:
        folder = self.folder / "sdk" / "apple"
        for name in (AppleSdkFiles.FRAMEWORK_NAME, AppleSdkFiles.LUA_NAME, "include", "lib/cmake/haylen"):
            (folder / name).mkdir(parents=True)
        engine = Repository.ENGINE / "platform" / "apple"
        shutil.copy(engine / AppleSdkFiles.PRIVACY_NAME, folder / AppleSdkFiles.PRIVACY_NAME)
        shutil.copytree(engine / AppleSdkFiles.SWIFT_HELPERS_NAME, folder / AppleSdkFiles.SWIFT_HELPERS_NAME)
        settings = {"frameworks": AppleFixture.FRAMEWORKS, "compileOptions": AppleFixture.COMPILE_OPTIONS}
        (folder / AppleSdkFiles.SETTINGS_NAME).write_text(json.dumps(settings), encoding="utf-8")
        licenses = tuple(SdkLicense.parse(entry) for entry in SdkLicenses.write(folder))
        slices = []
        for target in ApplePlatform.ALL:
            libraries = {
                SdkSlice.ENGINE: f"{AppleSdkFiles.FRAMEWORK_NAME}/{target.slice}/{AppleSdkFiles.LIBRARY_NAME}",
                SdkSlice.LUA: f"{AppleSdkFiles.LUA_NAME}/{target.slice}/{AppleSdkFiles.LUA_LIBRARY_NAME}",
            }
            slices.append(SdkSlice.of(target.engine_target(), tuple(target.target.architectures), libraries, {}, licenses, SdkSlice.Linkage.STATIC).describe())
        files = {
            AppleSdkFiles.FRAMEWORK: AppleSdkFiles.FRAMEWORK_NAME,
            AppleSdkFiles.LUA: AppleSdkFiles.LUA_NAME,
            AppleSdkFiles.SETTINGS: AppleSdkFiles.SETTINGS_NAME,
            AppleSdkFiles.PRIVACY: AppleSdkFiles.PRIVACY_NAME,
            AppleSdkFiles.SWIFT_HELPERS: AppleSdkFiles.SWIFT_HELPERS_NAME,
            AppleSdkFiles.INCLUDE: "include",
            AppleSdkFiles.CMAKE: "lib/cmake/haylen",
        }
        document = {
            "format": 1,
            "port": "apple",
            "portVersion": "1.0.0",
            "engineVersion": Repository.engine_version(),
            "revision": ToolingFixture.REVISION,
            "configuration": "Release",
            "slices": slices,
            "files": files,
        }
        (folder / SdkManifest.FILE).write_text(json.dumps(document), encoding="utf-8")
        return SdkManifest.load(folder)

    def app(self, document: dict, name: str = "app") -> Path:
        return self.tooling.app(document, name)

    def cpp_app(self, document: dict, name: str = "game") -> Path:
        folder = self.folder / name
        (folder / "src").mkdir(parents=True)
        (folder / "include").mkdir()
        (folder / "content").mkdir()
        (folder / "src" / "App.cpp").write_text("// The app.\n", encoding="utf-8")
        manifest = {
            "name": "Game",
            "identifier": "com.haylen.app.game",
            "version": "1.0.0",
            "category": "game",
            "kind": "cpp",
            "cpp": {"sources": ["src"], "includeFolders": ["include"], "definitions": ["GAME=1"]},
            **document,
        }
        (folder / AppManifest.FILE).write_text(json.dumps(manifest, indent=4), encoding="utf-8")
        return folder

    def plugin(self, app: Path, identifier: str, document: dict) -> Path:
        return self.tooling.plugin(app, identifier, document)

    def resolve(self, app: Path, target: str = "ios-simulator", configuration: str = "Debug", profile: str | None = None) -> ResolvedProduct:
        manifest = AppManifest.load(app, profile)
        source = PluginSource(manifest.folder, PluginLock.load(manifest.folder), self.context.process, self.context.terminal)
        resolver = ProjectResolver(self.registry, PluginResolver(manifest, source), SdkSelector((self.sdk,), ToolingFixture.REVISION), self.context.environment)
        return resolver.resolve(ProductRequest(app, target, Configuration(configuration), Configuration.RELEASE, None, profile=profile))

    def prepare(self, app: Path, target: str = "ios-simulator") -> PreparedProject:
        product = self.resolve(app, target)
        return self.backend.prepare(product, ProductFolders.of(app, product.identity))

    @staticmethod
    def spec(prepared: PreparedProject) -> dict:
        text = (prepared.folders.project / AppleProject.SPEC).read_text(encoding="utf-8")
        return json.loads(text[text.index("{") :])

    @staticmethod
    def plist(prepared: PreparedProject, name: str) -> dict:
        return plistlib.loads((prepared.folders.project / name).read_bytes())
