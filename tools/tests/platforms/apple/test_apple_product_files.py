import plistlib
import re
from pathlib import Path
from typing import ClassVar

import pytest

from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.process import Process
from tests.platforms.apple.apple_fixture import AppleFixture
from tests.support.native_binaries import NativeBinaries


class AppleProductFilesTest:
    """The binaries and files that plugins put into the bundle of an Apple app: the slice of an xcframework that the target takes, embedded and signed when it is dynamic and linked when it is static, the files and the licenses among the resources and the helpers of a Mac app in `Contents/Helpers`."""

    ARM64 = AppleFixture.ARM64
    X86_64 = AppleFixture.X86_64
    IOS_SIMULATOR = AppleFixture.IOS_SIMULATOR
    MACOS = 1

    VENDOR: ClassVar[dict[str, object]] = {"platforms": ["ios", "macos"], "parts": {"lua": {}}}

    @pytest.fixture
    def apple(self, tmp_path, monkeypatch) -> AppleFixture:
        return AppleFixture(tmp_path, monkeypatch)

    def vendor(self, apple: AppleFixture, contributions: list[dict]) -> tuple[Path, Path]:
        app = apple.app({"plugins": {"vendor": {}}})
        placed = [{"platforms": ["ios", "macos"], **contribution} for contribution in contributions]
        folder = apple.plugin(app, "vendor", {**AppleProductFilesTest.VENDOR, "contributions": placed})
        return app, folder

    @pytest.mark.parametrize("dynamic", [True, False])
    def test_a_dynamic_library_is_embedded_and_signed_and_a_static_one_is_linked(self, apple, dynamic: bool):
        app, folder = self.vendor(apple, [{"type": "productLibrary", "name": "Vendor.xcframework", "file": "Vendor.xcframework"}])
        AppleFixture.xcframework(folder / "Vendor.xcframework", dynamic)

        dependencies = AppleFixture.spec(apple.prepare(app))["targets"]["App"]["dependencies"]

        expected = {"framework": str(folder / "Vendor.xcframework"), "embed": dynamic, "codeSign": True} if dynamic else {"framework": str(folder / "Vendor.xcframework"), "embed": False}
        assert expected in dependencies

    def test_the_files_and_the_licenses_join_the_resources_and_a_helper_of_a_mac_app_its_helpers(self, apple):
        app, folder = self.vendor(
            apple,
            [
                {"type": "productFile", "file": "data/servers.json", "destination": "vendor/servers.json"},
                {"type": "license", "name": "vendor-sdk", "license": "LicenseRef-Vendor", "file": "LICENSE"},
                {"type": "helperExecutable", "platforms": ["macos"], "name": "vendor-helper", "file": "vendor-helper"},
            ],
        )
        (folder / "data").mkdir()
        (folder / "data" / "servers.json").write_text("{}\n", encoding="utf-8")
        (folder / "LICENSE").write_text("The license.\n", encoding="utf-8")
        (folder / "vendor-helper").write_bytes(NativeBinaries.macho([AppleProductFilesTest.ARM64, AppleProductFilesTest.X86_64], platform=AppleProductFilesTest.MACOS, filetype=2))

        prepared = apple.prepare(app, "macos")
        sources = AppleFixture.spec(prepared)["targets"]["App"]["sources"]

        project = prepared.folders.project
        assert {"path": str(project / "PluginFiles/vendor/servers.json"), "buildPhase": {"copyFiles": {"destination": "resources", "subpath": "vendor"}}, "group": "Plugins"} in sources
        assert {"path": str(project / "licenses"), "type": "folder", "buildPhase": "resources"} in sources
        assert (project / "licenses" / "vendor-sdk.txt").read_text(encoding="utf-8") == "The license.\n"
        helper = {
            "path": str(project / "PluginHelpers/vendor-helper"),
            "buildPhase": {"copyFiles": {"destination": "wrapper", "subpath": "Contents/Helpers"}},
            "group": "Plugins",
            "attributes": ["CodeSignOnCopy"],
        }
        assert helper in sources

    @pytest.mark.parametrize(
        ("contribution", "message"),
        [
            ({"type": "productFile", "file": "LICENSE", "destination": "app/LICENSE"}, 'lies at "app" of the resources of the app, which the app holds'),
            ({"type": "productFile", "file": "LICENSE", "destination": "Info.plist"}, 'lies at "Info.plist" of the resources of the app, which the system holds'),
            ({"type": "productLibrary", "name": "libvendor.dylib", "file": "libvendor.dylib"}, "is a dynamic library outside a framework"),
            ({"type": "productLibrary", "name": "Other.xcframework", "file": "Other.xcframework"}, 'has no slice for "ios-simulator"'),
        ],
    )
    def test_what_the_bundle_cannot_take_is_refused_with_its_reason(self, apple, contribution: dict, message: str):
        app, folder = self.vendor(apple, [contribution])
        (folder / "LICENSE").write_text("The license.\n", encoding="utf-8")
        cpus = [AppleProductFilesTest.ARM64, AppleProductFilesTest.X86_64]
        (folder / "libvendor.dylib").write_bytes(NativeBinaries.macho(cpus, platform=AppleProductFilesTest.IOS_SIMULATOR))
        AppleFixture.xcframework(folder / "Other.xcframework", True)
        (folder / "Other.xcframework" / "Info.plist").write_bytes(plistlib.dumps({"AvailableLibraries": []}))

        with pytest.raises(InvalidManifestError, match=re.escape(message)):
            apple.prepare(app)

    def test_a_slice_of_another_platform_is_refused(self, apple):
        app, folder = self.vendor(apple, [{"type": "productLibrary", "name": "Vendor.xcframework", "file": "Vendor.xcframework"}])
        AppleFixture.xcframework(folder / "Vendor.xcframework", True, platform=AppleProductFilesTest.MACOS)

        with pytest.raises(InvalidManifestError, match=re.escape('is built for another Apple platform than the target "ios-simulator"')):
            apple.prepare(app)

    def test_a_framework_whose_signature_does_not_verify_is_refused(self, apple):
        app, folder = self.vendor(apple, [{"type": "productLibrary", "name": "Vendor.xcframework", "file": "Vendor.xcframework"}])
        AppleFixture.xcframework(folder / "Vendor.xcframework", True)
        (folder / "Vendor.xcframework" / "_CodeSignature").mkdir()
        apple.context.process.attempt = lambda command, **options: Process.Answer(1, b"", b"A sealed resource is missing or invalid.")

        with pytest.raises(InvalidManifestError, match=re.escape("does not verify, so the framework changed after its vendor signed it")):
            apple.prepare(app)
