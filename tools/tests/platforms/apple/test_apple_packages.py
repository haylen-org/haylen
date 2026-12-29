import dataclasses
import json
import plistlib
from pathlib import Path

import pytest

from haylen.core.errors.build_error import BuildError
from haylen.core.errors.haylen_error import HaylenError
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.model.build_product import BuildProduct
from haylen.model.configuration import Configuration
from haylen.model.package_request import PackageRequest
from haylen.model.preparation_state import PreparationState
from haylen.model.prepared_project import PreparedProject
from haylen.model.product_folders import ProductFolders
from haylen.model.resolved_product import ResolvedProduct
from haylen.platforms.apple.apple_backend import AppleBackend
from haylen.platforms.apple.apple_credentials import AppleCredentials
from tests.platforms.apple.apple_fixture import AppleFixture


class ApplePackagesTest:
    """The packages of an Apple app hold the app that the build made and the verification checked, signed with what the environment names."""

    IDENTITY = "Developer ID Application: Sky (AB12CD34EF)"

    @pytest.fixture
    def key(self, tmp_path: Path) -> dict[str, str]:
        file = tmp_path / "AuthKey_KEY.p8"
        file.write_text("the private key", encoding="utf-8")
        return {AppleCredentials.KEY: str(file), AppleCredentials.KEY_ID: "KEY", AppleCredentials.ISSUER: "ISSUER"}

    @staticmethod
    def product(apple: AppleFixture, target: str, document: dict | None = None) -> ResolvedProduct:
        app = apple.app({"name": "Sky Garden", "identifier": "com.haylen.app.garden", "version": "1.2", "build": 7, **(document or {})})
        return apple.resolve(app, target, Configuration.RELEASE)

    @staticmethod
    def built(apple: AppleFixture, resolved: ResolvedProduct, mac: bool) -> BuildProduct:
        folders = ProductFolders.of(resolved.app.folder, resolved.identity)
        app = apple.folder / "derived" / "Sky Garden.app"
        contents = app / "Contents" if mac else app
        (contents / "MacOS").mkdir(parents=True)
        (contents / "Info.plist").write_bytes(plistlib.dumps({"CFBundleExecutable": "Sky Garden", "CFBundleIdentifier": "com.haylen.app.garden"}))
        (contents / ("MacOS/Sky Garden" if mac else "Sky Garden")).write_bytes(bytes.fromhex("cffaedfe"))
        if mac:
            (contents / "Frameworks").mkdir()
            (contents / "Frameworks" / "libmaps.dylib").write_bytes(bytes.fromhex("cffaedfe"))
        (folders.symbols / "Sky Garden.app.dSYM").mkdir(parents=True)
        state = PreparationState(generator="", backend="", backend_version="", template="", sdk="", profile=None, inputs="", output="", extra={})
        prepared = PreparedProject(product=resolved, folders=folders, project=folders.project, backend="apple", state=state, changed=False)
        return BuildProduct(prepared=prepared, path=app, kind="app", components=(), auxiliary=())

    @staticmethod
    def request(apple: AppleFixture, format_name: str, **options: object) -> PackageRequest:
        return PackageRequest(format_name, apple.folder / "dist", options)

    def test_a_mac_app_ships_for_both_processors(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        backend = AppleFixture(tmp_path, monkeypatch).backend
        assert backend.package_architectures("macos") == backend.package_architectures("catalyst") == ("arm64", "x86_64")
        assert backend.package_architectures("ios") is None

    def test_a_disk_image_without_an_identity_packs_the_app_as_it_is_and_says_so(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        apple = AppleFixture(tmp_path, monkeypatch, {})
        resolved = ApplePackagesTest.product(apple, "macos")
        apple.recorded.commands.clear()
        (image,) = apple.backend.package(ApplePackagesTest.built(apple, resolved, True), ApplePackagesTest.request(apple, "dmg"))
        assert image == str(apple.folder / "dist" / "Sky Garden-1.2.dmg")
        assert [command[0] for command in apple.recorded.commands] == ["ditto", "hdiutil"]
        assert "signed ad hoc" in apple.context.terminal.warnings[0]

    def test_a_disk_image_signs_from_the_inside_out_and_waits_for_the_notary_twice(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch, key: dict[str, str]):
        apple = AppleFixture(tmp_path, monkeypatch, {AppleCredentials.IDENTITY: ApplePackagesTest.IDENTITY, **key})
        given: dict[str, object] = {}

        def answer(command: list[str]) -> str:
            if "notarytool" in command:
                return json.dumps({"id": "1", "status": "Accepted"})
            return plistlib.dumps({"com.apple.security.app-sandbox": True, "com.apple.security.get-task-allow": True}).decode() if "--xml" in command else ""

        def run(command: list[object], **options: object) -> None:
            if "--entitlements" in command:
                given.update(plistlib.loads(Path(str(command[command.index("--entitlements") + 1])).read_bytes()))
            if command[0] == "ditto" and "-c" not in command:
                ApplePackagesTest.copy(Path(str(command[1])), Path(str(command[2])))
            apple.recorded.run(command, **options)

        resolved = ApplePackagesTest.product(apple, "macos")
        apple.recorded.answer = answer
        apple.context.process.run = run
        apple.recorded.commands.clear()
        apple.backend.package(ApplePackagesTest.built(apple, resolved, True), ApplePackagesTest.request(apple, "dmg"))

        signed = [Path(command[-1]).name for command in apple.recorded.commands if command[:2] == ["codesign", "--force"]]
        assert signed == ["libmaps.dylib", "Sky Garden.app", "Sky Garden-1.2.dmg"]
        assert given == {"com.apple.security.app-sandbox": True}
        steps = [command[1] for command in apple.recorded.commands if command[0] == "xcrun"]
        assert steps == ["notarytool", "stapler", "notarytool", "stapler"]
        assert not any("the private key" in part for command in apple.recorded.commands for part in command)

    @staticmethod
    def copy(source: Path, target: Path) -> None:
        for path in sorted(source.rglob("*")):
            if path.is_file():
                (target / path.relative_to(source)).parent.mkdir(parents=True, exist_ok=True)
                (target / path.relative_to(source)).write_bytes(path.read_bytes())

    def test_an_answer_of_the_notary_that_is_no_approval_fails_with_its_report(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch, key: dict[str, str]):
        apple = AppleFixture(tmp_path, monkeypatch, {AppleCredentials.IDENTITY: ApplePackagesTest.IDENTITY, **key})
        resolved = ApplePackagesTest.product(apple, "macos")
        built = ApplePackagesTest.built(apple, resolved, True)
        apple.recorded.answer = lambda command: "The signature of libmaps.dylib is invalid." if "log" in command else json.dumps({"id": "1", "status": "Invalid"}) if "submit" in command else ""
        apple.context.process.run = lambda command, **options: ApplePackagesTest.copy(Path(str(command[1])), Path(str(command[2]))) if command[0] == "ditto" and "-c" not in command else None
        with pytest.raises(BuildError, match='answered "Invalid"') as failure:
            apple.backend.package(built, ApplePackagesTest.request(apple, "dmg"))
        assert "libmaps.dylib is invalid" in failure.value.details

    def test_an_ipa_exports_the_built_app_for_where_it_goes(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch, key: dict[str, str]):
        apple = AppleFixture(tmp_path, monkeypatch, {"HAYLEN_APPLE_TEAM": "AB12CD34EF", **key})
        resolved = ApplePackagesTest.product(apple, "ios")

        def run(command: list[object], **options: object) -> None:
            apple.recorded.run(command, **options)
            if "-exportArchive" in command:
                exported = Path(str(command[command.index("-exportPath") + 1]))
                exported.mkdir(parents=True)
                (exported / "App.ipa").write_bytes(b"package")

        apple.context.process.run = run
        apple.recorded.answer = lambda command: "arm64"
        apple.recorded.commands.clear()
        (package,) = apple.backend.package(ApplePackagesTest.built(apple, resolved, False), ApplePackagesTest.request(apple, "ipa", method="release-testing"))
        assert Path(package).name == "Sky Garden-1.2-ios.ipa"
        assert not any("archive" in command or "build" in command for command in apple.recorded.commands), "The export never compiles the app again."

        staging = ProductFolders.of(resolved.app.folder, resolved.identity).root / "packages" / "ipa"
        options = plistlib.loads((staging / "ExportOptions.plist").read_bytes())
        assert options == {"method": "release-testing", "destination": "export", "signingStyle": "automatic", "teamID": "AB12CD34EF", "manageAppVersionAndBuildNumber": False}
        archived = plistlib.loads((staging / "App.xcarchive" / "Info.plist").read_bytes())["ApplicationProperties"]
        assert archived["ApplicationPath"] == "Applications/Sky Garden.app"
        assert (archived["CFBundleShortVersionString"], archived["CFBundleVersion"], archived["Architectures"]) == ("1.2", "7", ["arm64"])

    @pytest.mark.parametrize(
        ("target", "format_name", "options", "environment", "said"),
        [
            ("ios", "ipa", {}, {}, 'the command names none. Name it with "--option method=<method>", one of "app-store-connect", "release-testing", "enterprise" or "debugging"'),
            ("ios", "ipa", {"method": "store"}, {}, 'the command names "store"'),
            ("ios", "dmg", {}, {}, 'packages apps as "ipa", not as "dmg"'),
            ("ios-simulator", "ipa", {}, {}, "is a simulator"),
            ("macos", "dmg", {"method": "enterprise"}, {}, 'has no option "method"'),
            ("macos", "dmg", {}, {AppleCredentials.IDENTITY: IDENTITY}, "only once Apple notarized it"),
            ("macos", "dmg", {}, {AppleCredentials.KEY_ID: "KEY"}, 'lacks "HAYLEN_APPLE_API_KEY" and "HAYLEN_APPLE_API_ISSUER"'),
            ("macos", "pkg", {}, {}, "are signed with a development team"),
        ],
    )
    def test_what_a_package_lacks_stops_before_anything_builds(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch, target: str, format_name: str, options: dict, environment: dict, said: str):
        apple = AppleFixture(tmp_path, monkeypatch, environment)
        resolved = ApplePackagesTest.product(apple, target)
        with pytest.raises(HaylenError) as failure:
            apple.backend.check_package(resolved, ApplePackagesTest.request(apple, format_name, **options))
        assert said in failure.value.message

    def test_a_debug_build_has_no_package(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        apple = AppleFixture(tmp_path, monkeypatch, {})
        resolved = ApplePackagesTest.product(apple, "macos")
        debug = dataclasses.replace(resolved, request=dataclasses.replace(resolved.request, configuration=Configuration.DEBUG))
        with pytest.raises(InvalidOptionError, match='ship its Release build, and the command builds "Debug"'):
            AppleBackend(apple.context).check_package(debug, ApplePackagesTest.request(apple, "dmg"))
