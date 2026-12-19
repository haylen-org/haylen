import json
import re
from pathlib import Path
from typing import ClassVar

import pytest

from haylen.core.errors.invalid_contribution_error import InvalidContributionError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.repository import Repository
from haylen.model.plugin_list import PluginList
from haylen.platforms.apple.apple_scenes import AppleScenes
from tests.platforms.apple.apple_fixture import AppleFixture


class AppleScenesTest:
    """The scenes of roles of the system that plugins run with `appleScene` contributions: they join the scene manifest of the Info.plist under the id of their plugin, one plugin owns each role and no plugin takes a role of the engine."""

    CAR_ROLE = "CPTemplateApplicationSceneSessionRoleApplication"
    CAR: ClassVar[dict[str, object]] = {"type": "appleScene", "platforms": ["ios"], "role": CAR_ROLE, "delegateClass": "CarSceneDelegate", "sceneClass": "CPTemplateApplicationScene"}

    @pytest.fixture
    def apple(self, tmp_path, monkeypatch) -> AppleFixture:
        return AppleFixture(tmp_path, monkeypatch)

    def plugin(self, apple: AppleFixture, app: Path, identifier: str, scene: dict[str, object]) -> None:
        apple.plugin(app, identifier, {"implementations": {"ios": "native"}, "contributions": [scene]})

    def test_a_scene_joins_the_scene_manifest_of_the_info_plist(self, apple):
        app = apple.app({"plugins": {"car": {}}})
        self.plugin(apple, app, "car", AppleScenesTest.CAR)
        manifest = AppleFixture.plist(apple.prepare(app), "Info.plist")[AppleScenes.MANIFEST]
        assert manifest["UIApplicationSupportsMultipleScenes"] is True
        assert manifest[AppleScenes.CONFIGURATIONS] == {
            AppleScenesTest.CAR_ROLE: [{"UISceneConfigurationName": "car", "UISceneDelegateClassName": "CarSceneDelegate", "UISceneClassName": "CPTemplateApplicationScene"}]
        }

    def test_the_plugin_list_names_the_scenes_of_a_plugin_without_a_class(self, apple):
        app = apple.app({"plugins": {"car": {}}})
        self.plugin(apple, app, "car", AppleScenesTest.CAR)
        listed = json.loads((apple.prepare(app).folders.project / PluginList.FILE).read_text(encoding="utf-8"))
        scene = {"role": AppleScenesTest.CAR_ROLE, "delegateClass": "CarSceneDelegate", "sceneClass": "CPTemplateApplicationScene"}
        assert listed == {"plugins": [{"id": "car", "version": "1.0.0", "parameters": {}, "scenes": [scene]}]}

    def test_an_app_without_scenes_keeps_the_manifest_of_the_template(self, apple):
        app = apple.app({})
        manifest = AppleFixture.plist(apple.prepare(app), "Info.plist")[AppleScenes.MANIFEST]
        assert manifest == {"UIApplicationSupportsMultipleScenes": True}

    def test_two_plugins_with_one_role_fail_with_both_owners(self, apple):
        app = apple.app({"plugins": {"car": {}, "maps": {}}})
        self.plugin(apple, app, "car", AppleScenesTest.CAR)
        self.plugin(apple, app, "maps", AppleScenesTest.CAR)
        message = f'The contribution "appleScene" with "role" "{AppleScenesTest.CAR_ROLE}" comes from one owner of an app, and both "car" at '
        with pytest.raises(InvalidContributionError, match=re.escape(message) + r'.* and "maps" at '):
            apple.resolve(app)

    def test_one_plugin_runs_scenes_of_several_roles(self, apple):
        cluster = {**AppleScenesTest.CAR, "role": "CPTemplateApplicationInstrumentClusterSceneSessionRoleApplication", "sceneClass": "CPTemplateApplicationInstrumentClusterScene"}
        app = apple.app({"plugins": {"car": {}}})
        apple.plugin(app, "car", {"implementations": {"ios": "native"}, "contributions": [AppleScenesTest.CAR, cluster]})
        configurations = AppleFixture.plist(apple.prepare(app), "Info.plist")[AppleScenes.MANIFEST][AppleScenes.CONFIGURATIONS]
        assert sorted(configurations) == ["CPTemplateApplicationInstrumentClusterSceneSessionRoleApplication", AppleScenesTest.CAR_ROLE]

    @pytest.mark.parametrize("role", AppleScenes.ENGINE_ROLES)
    def test_a_role_of_the_engine_fails_with_its_plugin(self, apple, role):
        app = apple.app({"plugins": {"car": {}}})
        self.plugin(apple, app, "car", {**AppleScenesTest.CAR, "role": role})
        with pytest.raises(InvalidContributionError, match=re.escape('The plugin "car" at ') + r".*" + re.escape(f'declares a scene of the role "{role}", which the engine runs itself.')):
            apple.prepare(app)

    def test_a_scene_names_its_role_and_both_classes(self, apple):
        app = apple.app({"plugins": {"car": {}}})
        self.plugin(apple, app, "car", {key: value for key, value in AppleScenesTest.CAR.items() if key != "sceneClass"})
        with pytest.raises(UnsupportedTargetError, match='needs "sceneClass"'):
            apple.resolve(app)

    def test_macos_runs_no_scenes(self, apple):
        app = apple.app({"plugins": {"car": {}}})
        apple.plugin(app, "car", {"implementations": {"macos": "native"}, "contributions": [{**AppleScenesTest.CAR, "platforms": ["macos"]}]})
        with pytest.raises(UnsupportedTargetError, match=r'"appleScene" .* is of a type that no backend of "macos" reads'):
            apple.resolve(app, "macos")

    def test_the_runtime_keeps_the_same_roles_of_the_engine(self):
        source = (Repository.ENGINE / "src" / "platform" / "PluginScenes.hpp").read_text(encoding="utf-8")
        declared = re.search(r"kEngineRoles\{(.*?)\};", source)
        assert declared is not None
        assert tuple(re.findall(r'"(\w+)"', declared.group(1))) == AppleScenes.ENGINE_ROLES
