import re
from pathlib import Path
from typing import ClassVar

import pytest

from haylen.content.release_tool import ReleaseTool
from haylen.core.errors.build_error import BuildError
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.model.configuration import Configuration
from haylen.model.package_request import PackageRequest
from haylen.model.prepared_project import PreparedProject
from haylen.model.product_folders import ProductFolders
from haylen.platforms.apple.apple_project import AppleProject
from haylen.platforms.apple.apple_signing import AppleSigning
from tests.content.content_fixture import ContentFixture
from tests.platforms.apple.apple_fixture import AppleFixture


class AppleSigningTest:
    """A Mac app holds the entitlements that Apple ties to a provisioning profile only with the signature of a team: with one it declares every entitlement and signs with it, and without one its build signs ad hoc, leaves those out in both configurations alike and names each one."""

    TEAM = "ABCDE12345"
    FREE: ClassVar[dict[str, object]] = {"com.apple.security.device.camera": True, "com.apple.security.network.client": True}
    TIED: ClassVar[dict[str, object]] = {"aps-environment": "production", "com.apple.developer.icloud-container-identifiers": ["iCloud.com.example.notes"], "keychain-access-groups": ["shared"]}
    GROUPS: ClassVar[dict[str, object]] = {AppleSigning.APPLICATION_GROUPS: ["group.com.example.notes"]}
    WIDGET: ClassVar[dict[str, object]] = {
        "type": "apple.appExtension",
        "platforms": ["macos"],
        "name": "Shelf",
        "kind": "appExtension",
        "point": "com.apple.widgetkit-extension",
        "sources": "shelf",
        "entitlements": {**GROUPS, "com.apple.security.app-sandbox": True},
    }

    @pytest.fixture
    def apple(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch) -> AppleFixture:
        content = ContentFixture(tmp_path / "content", monkeypatch)
        monkeypatch.setattr(ReleaseTool, "of", staticmethod(lambda context, product: content.releases))
        return AppleFixture(tmp_path / "apple", monkeypatch)

    def app(self, apple: AppleFixture, team: str | None = None, settings: dict | None = None) -> Path:
        """An app with entitlements of both kinds, from its own section, from its app groups and from the extension of a plugin."""
        signing = {**({"team": team} if team else {}), **({"buildSettings": settings} if settings else {})}
        document = {
            "storage": {"appGroups": ["group.com.example.notes"]},
            "plugins": {"shelf": {}},
            "platforms": {"apple": signing, "macos": {"entitlements": {**AppleSigningTest.FREE, **AppleSigningTest.TIED}}},
        }
        app = apple.app(document)
        (apple.plugin(app, "shelf", {"platforms": ["macos"], "contributions": [AppleSigningTest.WIDGET]}) / "shelf").mkdir(exist_ok=True)
        return app

    def prepare(self, apple: AppleFixture, app: Path, configuration: Configuration) -> PreparedProject:
        product = apple.resolve(app, "macos", configuration.value)
        return apple.backend.prepare(product, ProductFolders.of(app, product.identity))

    def declared(self, prepared: PreparedProject) -> tuple[dict, dict]:
        return AppleFixture.plist(prepared, AppleProject.ENTITLEMENTS), AppleFixture.plist(prepared, "extensions/Shelf/Shelf.entitlements")

    def settings(self, prepared: PreparedProject, target: str = "App") -> dict:
        return AppleFixture.spec(prepared)["targets"][target]["settings"]["base"]

    @pytest.mark.parametrize("configuration", list(Configuration))
    def test_a_mac_app_without_a_team_leaves_out_what_needs_a_profile(self, apple, configuration):
        prepared = self.prepare(apple, self.app(apple), configuration)
        assert self.declared(prepared) == (AppleSigningTest.FREE, {"com.apple.security.app-sandbox": True})
        for target in ("App", "Shelf"):
            assert self.settings(prepared, target)["CODE_SIGN_IDENTITY"] == "-"
            assert "DEVELOPMENT_TEAM" not in self.settings(prepared, target)

    @pytest.mark.parametrize("configuration", list(Configuration))
    def test_a_mac_app_with_a_team_declares_everything_and_signs_with_it(self, apple, configuration):
        prepared = self.prepare(apple, self.app(apple, AppleSigningTest.TEAM), configuration)
        assert self.declared(prepared) == ({**AppleSigningTest.FREE, **AppleSigningTest.TIED, **AppleSigningTest.GROUPS}, AppleSigningTest.WIDGET["entitlements"])
        for target in ("App", "Shelf"):
            settings = self.settings(prepared, target)
            assert (settings["CODE_SIGN_STYLE"], settings["DEVELOPMENT_TEAM"], settings["REGISTER_APP_GROUPS"]) == ("Automatic", AppleSigningTest.TEAM, "YES")
            assert "CODE_SIGN_IDENTITY" not in settings

    def test_a_mac_app_without_such_an_entitlement_signs_ad_hoc_also_with_a_team(self, apple):
        app = apple.app({"platforms": {"apple": {"team": AppleSigningTest.TEAM}, "macos": {"entitlements": AppleSigningTest.FREE}}})
        prepared = self.prepare(apple, app, Configuration.DEBUG)
        assert AppleFixture.plist(prepared, AppleProject.ENTITLEMENTS) == AppleSigningTest.FREE
        assert self.settings(prepared)["CODE_SIGN_IDENTITY"] == "-"

    def test_a_simulator_keeps_every_entitlement_without_a_team(self, apple):
        app = apple.app({"storage": {"appGroups": ["group.com.example.notes"]}, "platforms": {"ios": {"entitlements": {"aps-environment": "development"}}}})
        assert AppleFixture.plist(apple.prepare(app), AppleProject.ENTITLEMENTS) == {"aps-environment": "development", **AppleSigningTest.GROUPS}

    def test_the_team_of_the_environment_prepares_the_project_again(self, apple):
        app = self.app(apple)
        self.prepare(apple, app, Configuration.DEBUG)
        apple.context.environment[AppleSigning.TEAM_VARIABLE] = AppleSigningTest.TEAM
        prepared = self.prepare(apple, app, Configuration.DEBUG)
        assert self.settings(prepared)["DEVELOPMENT_TEAM"] == AppleSigningTest.TEAM
        assert AppleSigningTest.TIED.items() <= self.declared(prepared)[0].items()
        assert not self.prepare(apple, app, Configuration.DEBUG).changed

    @pytest.mark.parametrize(("team", "settings", "advice"), [(None, None, 'Name your team in "platforms.apple.team"'), (TEAM, {"CODE_SIGN_IDENTITY": "-"}, 'Take "CODE_SIGN_IDENTITY" out')])
    def test_every_build_names_what_it_leaves_out_and_what_brings_it_back(self, apple, team, settings, advice):
        app = self.app(apple, team, settings)
        for _ in range(2):
            apple.context.terminal.warnings.clear()
            with pytest.raises(BuildError, match="Xcode built no app"):
                apple.backend.build(self.prepare(apple, app, Configuration.DEBUG))
            (warning,) = apple.context.terminal.warnings
            assert all(f'"{entitlement}"' in warning for entitlement in (*AppleSigningTest.TIED, AppleSigning.APPLICATION_GROUPS))
            assert not any(entitlement in warning for entitlement in AppleSigningTest.FREE)
            assert advice in warning

    def test_a_team_without_a_profile_stops_the_build_with_what_to_do(self, apple, monkeypatch):
        prepared = self.prepare(apple, self.app(apple, AppleSigningTest.TEAM), Configuration.DEBUG)
        lines = ["CompileC App.o", 'error: "App" requires a provisioning profile. Enable development signing in the editor. (in target "App")']

        def refuse(command: list[object], **options: object) -> None:
            for line in lines:
                options["read"](f"{line}\n")
            raise BuildError('The command "xcodebuild" failed with exit code 65.', details=lines[-1])

        monkeypatch.setattr(apple.context.process, "run", refuse)
        with pytest.raises(BuildError, match=re.escape("Sign in to Xcode with an account of the team")) as failure:
            apple.backend.build(prepared)
        assert 'the build leaves out "aps-environment"' in failure.value.message
        assert failure.value.details == lines[1]
        lines.pop()
        with pytest.raises(BuildError, match="failed with exit code 65"):
            apple.backend.build(prepared)

    def test_a_disk_image_takes_no_app_that_signs_with_a_team_for_its_entitlements(self, apple):
        for team in (None, AppleSigningTest.TEAM):
            product = apple.resolve(self.app(apple, team), "macos", Configuration.RELEASE.value)
            request = PackageRequest("dmg", apple.folder / "dist", {})
            if team is None:
                apple.backend.check_package(product, request)
                continue
            with pytest.raises(InvalidOptionError, match=re.escape('The format "dmg" takes no app with "aps-environment"')):
                apple.backend.check_package(product, request)
