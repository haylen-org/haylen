import json
import re

import pytest

from haylen.core.errors.haylen_error import HaylenError
from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.model.app_manifest import AppManifest
from haylen.model.package_layout import PackageLayout
from haylen.resolution.app_package import AppPackage
from haylen.resolution.app_plugins import AppPlugins
from tests.support.tooling_fixture import ToolingFixture


class EnvironmentManifestsTest:
    """The values of environment variables in `haylen.json` and `plugin.json`, from the files to the resolved project, the package and `project inspect`."""

    SECRET = "s3cr3t-of-the-store"

    @staticmethod
    def fixture(tmp_path, **environment) -> ToolingFixture:
        fixture = ToolingFixture(tmp_path)
        fixture.context.environment.update(environment)
        fixture.sdk()
        return fixture

    @staticmethod
    def store(fixture: ToolingFixture, app, parameters: dict | None = None) -> None:
        """A plugin with an engine part that takes a secret, whose default names the variable `STORE_SECRET`."""
        secret = {"type": "string", "description": "The secret of the client.", "secret": True, "required": True, "default": "$ENV{STORE_SECRET}", "engine": True}
        parts = {"lua": {}, "engine": {"cmake": "engine", "entry": "haylen_plugin_store"}}
        folder = fixture.plugin(app, "store", {"parts": parts, "parameters": {"clientSecret": secret, **(parameters or {})}})
        (folder / "engine").mkdir(exist_ok=True)
        (folder / "engine" / "CMakeLists.txt").write_text("", encoding="utf-8")

    @staticmethod
    def packaged(layout: PackageLayout, path: str) -> dict:
        return json.loads(layout.files()[path].read_text(encoding="utf-8"))

    def test_the_identity_and_the_sections_take_the_values_and_the_package_carries_them(self, tmp_path):
        fixture = self.fixture(tmp_path, APP_ID="com.example.game", BUILD="41", TITLE="Garden")
        app = fixture.app({"identifier": "$ENV{APP_ID}", "build": "$ENV{BUILD}", "window": {"title": "$ENV{TITLE} $$ENV{TITLE}"}})

        product = fixture.resolve(app)

        assert (product.app.identifier, product.app.build) == ("com.example.game", 41)
        carried = self.packaged(product.primary.package, "haylen.json")
        assert (carried["identifier"], carried["build"], carried["window"]["title"]) == ("com.example.game", 41, "Garden $$ENV{TITLE}")
        assert "$ENV{APP_ID}" in (app / AppManifest.FILE).read_text(encoding="utf-8"), "The file of the app keeps its text."

    def test_two_apps_with_one_plugin_build_on_one_machine_each_with_its_own_secret(self, tmp_path):
        fixture = self.fixture(tmp_path, FIRST_SECRET="first", STORE_SECRET="second")
        named = fixture.app({"plugins": {"store": {"parameters": {"clientSecret": "$ENV{FIRST_SECRET}"}}}}, "first")
        plain = fixture.app({"plugins": {"store": {}}}, "second")
        for app in (named, plain):
            self.store(fixture, app)

        assert [fixture.resolve(app).primary.engine_parts[0].values() for app in (named, plain)] == [{"clientSecret": "first"}, {"clientSecret": "second"}]

    def test_a_secret_reaches_no_description_and_no_file_of_the_package(self, tmp_path):
        fixture = self.fixture(tmp_path, GAME_SECRET=self.SECRET)
        app = fixture.app({"plugins": {"store": {"parameters": {"clientSecret": "$ENV{GAME_SECRET}"}}}})
        self.store(fixture, app)

        product = fixture.resolve(app)

        assert product.primary.engine_parts[0].values() == {"clientSecret": self.SECRET}
        assert self.SECRET not in json.dumps(product.describe(), default=str)
        for layout in (product.primary.package, AppPackage.read(fixture.context, app)):
            assert self.packaged(layout, "haylen.json")["plugins"]["store"]["parameters"] == {}
            assert "default" not in self.packaged(layout, "plugins/store/plugin.json")["parameters"]["clientSecret"]
            assert not any(self.SECRET.encode() in path.read_bytes() for path in layout.files().values())

    def test_a_missing_secret_names_the_variable_that_the_app_chose(self, tmp_path):
        fixture = self.fixture(tmp_path)
        app = fixture.app({"plugins": {"store": {"parameters": {"clientSecret": "$ENV{GAME_SECRET}"}}}})
        self.store(fixture, app)

        with pytest.raises(InvalidManifestError, match=re.escape('takes its value from the environment variable "GAME_SECRET", which is not set.')):
            fixture.resolve(app).primary.engine_parts[0].values()

    @pytest.mark.parametrize("given", [None, "$ENV{ZOOM}"])
    def test_a_parameter_takes_its_type_and_the_plugin_that_ships_holds_it(self, tmp_path, given):
        fixture = self.fixture(tmp_path, ZOOM="4", DEFAULT_ZOOM="2", STORE_SECRET="x")
        app = fixture.app({"plugins": {"store": {"parameters": {"zoom": given} if given else {}}}})
        self.store(fixture, app, {"zoom": {"type": "integer", "description": "The zoom.", "default": "$ENV{DEFAULT_ZOOM}"}})

        project = fixture.resolve(app).primary

        assert project.plugins[0].parameters["zoom"] == (4 if given else 2)
        assert self.packaged(project.package, "plugins/store/plugin.json")["parameters"]["zoom"]["default"] == 2

    def test_a_build_needs_only_the_variables_that_it_reads(self, tmp_path):
        fixture = self.fixture(tmp_path, STORE_SECRET="x")
        app = fixture.app(
            {"platforms": {"fake": {"signing": "$ENV{TEAM}"}}, "plugins": {"store": {"parameters": {"key": "own"}}}, "profiles": {"beta": {"parameters": {"store": {"key": "$ENV{BETA_KEY}"}}}}}
        )
        parameters = {
            "key": {"type": "string", "description": "The key.", "default": "$ENV{STORE_KEY}", "required": True},
            "page": {"type": "string", "description": "The page.", "default": "$ENV{STORE_PAGE}"},
        }
        self.store(fixture, app, parameters)
        with pytest.raises(HaylenError, match=re.escape('The key "platforms.fake.signing" of')) as raised:
            fixture.resolve(app)
        assert '"TEAM"' in raised.value.message

        fixture.context.environment["TEAM"] = "ABC"
        project = fixture.resolve(app).primary

        assert dict(project.plugins[0].parameters) == {"key": "own"}, "An optional default without its variable is left out."
        read = {(reading["variable"], reading["set"]) for reading in project.describe()["environment"]}
        assert read == {("TEAM", True), ("STORE_SECRET", True), ("STORE_PAGE", False)}
        assert "$ENV{" not in project.package.files()["haylen.json"].read_text(encoding="utf-8")
        with pytest.raises(HaylenError, match=re.escape('"BETA_KEY", which is not set.')):
            fixture.resolve(app, profile="beta")

    def test_a_contribution_reads_the_environment_and_the_parameters_once(self, tmp_path):
        fixture = self.fixture(tmp_path, HOST="${path}.example.com")
        app = fixture.app({"plugins": {"kit": {"parameters": {"path": "$$ENV{HOST}"}}}})
        package = {"type": "fake.package", "platforms": ["fake"], "url": "https://$ENV{HOST}/${path}", "version": "1"}
        fixture.plugin(app, "kit", {"parameters": {"path": {"type": "string", "description": "A path."}}, "contributions": [package]})

        contribution = fixture.resolve(app).primary.of_type("fake.package")[0]

        assert contribution.field("url") == "https://${path}.example.com/$ENV{HOST}"

    def test_the_commands_that_edit_the_plugins_keep_the_text_and_need_no_variable(self, tmp_path):
        fixture = self.fixture(tmp_path)
        app = fixture.app({"version": "$ENV{VERSION}", "plugins": {"store": {"parameters": {"clientSecret": "$ENV{GAME_SECRET}"}}}})
        self.store(fixture, app)
        fixture.plugin(tmp_path / "other", "kit", {})

        plugins = AppPlugins(fixture.context, app)
        plugins.add(str(tmp_path / "other" / "plugins" / "kit"), None, None, False)

        written = json.loads((app / AppManifest.FILE).read_text(encoding="utf-8"))
        assert (written["version"], written["plugins"]["store"]["parameters"]["clientSecret"]) == ("$ENV{VERSION}", "$ENV{GAME_SECRET}")
        assert [secret.variable for secret in plugins.statuses()[0].secrets] == ["GAME_SECRET"]
