import re

import pytest

from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.platforms.apple.apple_project import AppleProject
from tests.platforms.apple.apple_fixture import AppleFixture


class ImmersiveSpacesTest:
    """The immersive spaces of a visionOS app, which the Swift helpers of the SDK compile for the immersive modes of "xr.modes" through conditions of the Swift compiler, and which run from visionOS 26."""

    @pytest.fixture
    def apple(self, tmp_path, monkeypatch) -> AppleFixture:
        return AppleFixture(tmp_path, monkeypatch)

    @staticmethod
    def settings(apple: AppleFixture, document: dict, target: str, name: str) -> dict:
        prepared = apple.prepare(apple.app(document, name), target)
        return AppleFixture.spec(prepared)["targets"][AppleProject.TARGET]["settings"]["base"]

    def test_a_visionos_app_compiles_the_space_of_each_immersive_mode(self, apple):
        document = {"xr": {"modes": ["immersiveAr", "immersiveVr"]}, "platforms": {"visionos": {"minimumSystemVersion": "26.0"}}}
        settings = ImmersiveSpacesTest.settings(apple, document, "visionos-simulator", "both")
        assert settings["SWIFT_ACTIVE_COMPILATION_CONDITIONS"] == ["$(inherited)", "HAYLEN_XR_IMMERSIVE_VR", "HAYLEN_XR_IMMERSIVE_AR"]

        given = {**document, "platforms": {**document["platforms"], "apple": {"buildSettings": {"SWIFT_ACTIVE_COMPILATION_CONDITIONS": "APP_FLAG"}}}}
        joined = ImmersiveSpacesTest.settings(apple, given, "visionos-simulator", "joined")
        assert joined["SWIFT_ACTIVE_COMPILATION_CONDITIONS"] == ["$(inherited)", "HAYLEN_XR_IMMERSIVE_VR", "HAYLEN_XR_IMMERSIVE_AR", "APP_FLAG"]

    def test_only_visionos_compiles_immersive_spaces(self, apple):
        assert "SWIFT_ACTIVE_COMPILATION_CONDITIONS" not in ImmersiveSpacesTest.settings(apple, {"xr": {"modes": ["immersiveVr"]}}, "ios-simulator", "phone")
        assert "SWIFT_ACTIVE_COMPILATION_CONDITIONS" not in ImmersiveSpacesTest.settings(apple, {}, "visionos-simulator", "window")

    def test_immersive_spaces_need_visionos_26(self, apple):
        for name, platforms in (("unset", {}), ("older", {"visionos": {"minimumSystemVersion": "2.0"}})):
            app = apple.app({"xr": {"modes": ["immersiveVr"]}, "platforms": platforms}, name)
            origin = apple.resolve(app).app.origin
            expected = f'The immersive modes of "xr.modes" of `{origin}` run on visionOS 26.0 and newer. Set "platforms.visionos.minimumSystemVersion" to "26.0" or newer, or leave the immersive modes out of the app.'
            with pytest.raises(UnsupportedTargetError, match=re.escape(expected)):
                apple.resolve(app, "visionos-simulator")
