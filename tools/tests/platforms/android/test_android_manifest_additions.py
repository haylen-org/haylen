import pytest

from haylen.core.errors.invalid_contribution_error import InvalidContributionError
from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from tests.platforms.android.android_fixture import AndroidFixture


class AndroidManifestAdditionsTest:
    CAR_GAME = '<meta-data android:name="distractionOptimized" android:value="true" />'
    GLASSES = '<intent-filter>\n    <action android:name="android.intent.action.MAIN" />\n    <category android:name="com.example.glasses.LAUNCHER" />\n</intent-filter>'

    @staticmethod
    def manifest(fixture: AndroidFixture, plugins: dict[str, list[dict]], document: dict | None = None) -> str:
        app = fixture.app({"plugins": {name: {} for name in plugins}, **(document or {})})
        for name, contributions in plugins.items():
            fixture.plugin(app, name, {"contributions": [{"type": "android.manifest", "platforms": ["android"], **contribution} for contribution in contributions]})
        project = fixture.prepare(fixture.resolve(app)).project
        return (project / "app" / "src" / "main" / "AndroidManifest.xml").read_text(encoding="utf-8")

    def test_plugins_give_the_activity_of_the_engine_attributes_and_children(self, tmp_path):
        fixture = AndroidFixture(tmp_path)
        manifest = AndroidManifestAdditionsTest.manifest(
            fixture,
            {
                "pip": [{"activity": {"attributes": {"supportsPictureInPicture": "true", "launchMode": "singleTop"}}}],
                "car": [{"activity": {"children": [AndroidManifestAdditionsTest.CAR_GAME]}, "application": {"attributes": {"resizeableActivity": "true"}}}],
                "glasses": [{"activity": {"children": [AndroidManifestAdditionsTest.GLASSES]}}],
            },
        )
        activity = manifest[manifest.index("<activity") : manifest.index("</activity>")]

        assert 'android:supportsPictureInPicture="true"' in activity
        assert activity.count("android:launchMode=") == 1
        assert f"            {AndroidManifestAdditionsTest.CAR_GAME}" in activity
        assert '                <category android:name="com.example.glasses.LAUNCHER" />' in activity
        assert 'android:resizeableActivity="true"' in manifest[manifest.index("<application") : manifest.index("<activity")]

    def test_an_attribute_that_two_owners_give_differently_names_both(self, tmp_path):
        fixture = AndroidFixture(tmp_path)
        with pytest.raises(InvalidContributionError, match=r'"android:launchMode" is "standard" for the plugin "pip", while the engine, .* gives "singleTop"'):
            AndroidManifestAdditionsTest.manifest(fixture, {"pip": [{"activity": {"attributes": {"launchMode": "standard"}}}]})

        app = AndroidFixture(tmp_path / "plugins")
        with pytest.raises(InvalidContributionError, match=r'"android.manifest.activity.attributes.resizeableActivity" is "true" for "one" and "false" for "two"'):
            AndroidManifestAdditionsTest.manifest(app, {"one": [{"activity": {"attributes": {"resizeableActivity": "true"}}}], "two": [{"activity": {"attributes": {"resizeableActivity": "false"}}}]})

        section = AndroidFixture(tmp_path / "section")
        document = {"platforms": {"android": {"manifest": {"applicationAttributes": {"allowBackup": "false"}}}}}
        with pytest.raises(InvalidManifestError, match=r'"platforms.android.manifest.applicationAttributes.allowBackup" is "false", while the plugin "backup" gives "true"'):
            AndroidManifestAdditionsTest.manifest(section, {"backup": [{"application": {"attributes": {"allowBackup": "true"}}}]}, document)

    def test_a_child_that_is_no_element_fails_with_its_owner(self, tmp_path):
        fixture = AndroidFixture(tmp_path)
        with pytest.raises(InvalidContributionError, match=r'The contribution "android.manifest" of the plugin "broken" gives the application a child that is no element of XML'):
            AndroidManifestAdditionsTest.manifest(fixture, {"broken": [{"application": {"children": ["<meta-data android:name="]}}]})
