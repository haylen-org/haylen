import xml.etree.ElementTree

import pytest

from haylen.core.errors.invalid_contribution_error import InvalidContributionError
from haylen.platforms.android.android_verification import AndroidVerification
from tests.platforms.android.android_fixture import AndroidFixture


class AndroidVerificationTest:
    REFUSAL = """> Dependency verification failed for configuration ':app:debugRuntimeClasspath'
  2 artifacts failed verification:
    - app-1.8.0.aar (androidx.car.app:app:1.8.0) from repository Google
    - guava-32.0.1-android.pom (com.google.guava:guava:32.0.1-android) from repository MavenRepo
"""

    @staticmethod
    def metadata(group: str, name: str, version: str, artifact: str, value: str) -> str:
        return (
            f'<verification-metadata xmlns="{AndroidVerification.NAMESPACE}"><components><component group="{group}" name="{name}" version="{version}">'
            f'<artifact name="{artifact}"><sha256 value="{value}"/></artifact></component></components></verification-metadata>'
        )

    @staticmethod
    def hashes(text: str) -> dict[tuple[str, str], str]:
        root = xml.etree.ElementTree.fromstring(text)
        found = {}
        for component in root.iter(f"{AndroidVerification.TAG}component"):
            for artifact in component.iter(f"{AndroidVerification.TAG}artifact"):
                found[(component.get("name", ""), artifact.get("name", ""))] = artifact.find(f"{AndroidVerification.TAG}sha256").get("value")
        return found

    def test_the_project_joins_the_hashes_of_the_plugin_modules_to_those_of_the_template(self, tmp_path):
        fixture = AndroidFixture(tmp_path)
        app = fixture.app({"plugins": {"car": {}}})
        module = fixture.plugin(app, "car", {}) / "android"
        (module / AndroidVerification.PLUGIN_FILE).write_text(AndroidVerificationTest.metadata("androidx.car.app", "app", "1.8.0", "app-1.8.0.aar", "ab" * 32), encoding="utf-8")

        project = fixture.prepare(fixture.resolve(app)).project
        text = (project / AndroidVerification.FILE).read_text(encoding="utf-8")

        hashes = AndroidVerificationTest.hashes(text)
        assert hashes[("app", "app-1.8.0.aar")] == "ab" * 32
        assert hashes.items() >= AndroidVerificationTest.hashes(AndroidVerification.TEMPLATE.read_text(encoding="utf-8")).items()
        assert '<trust group="dev.haylen"/>' in text
        assert not (project / "plugins" / "car" / AndroidVerification.PLUGIN_FILE).exists()

    def test_two_owners_that_give_one_artifact_different_hashes_stop_the_preparation(self, tmp_path):
        fixture = AndroidFixture(tmp_path)
        app = fixture.app({"plugins": {"first": {}, "second": {}}})
        for identifier, value in (("first", "ab"), ("second", "cd")):
            module = fixture.plugin(app, identifier, {}) / "android"
            (module / AndroidVerification.PLUGIN_FILE).write_text(AndroidVerificationTest.metadata("com.example", "sdk", "1.0", "sdk-1.0.aar", value * 32), encoding="utf-8")

        with pytest.raises(InvalidContributionError, match=r'plugin "first" and of the plugin "second" give the artifact "sdk-1.0.aar"'):
            fixture.prepare(fixture.resolve(app))

    def test_a_refused_artifact_names_the_plugin_whose_module_declares_it(self, tmp_path):
        car = tmp_path / "car"
        other = tmp_path / "other"
        for module, script in ((car, 'implementation("androidx.car.app:app:1.8.0")'), (other, 'implementation("dev.haylen:haylen-plugin-api:1")')):
            module.mkdir()
            (module / "build.gradle.kts").write_text(script, encoding="utf-8")

        error = AndroidVerification.explain(AndroidVerificationTest.REFUSAL, (("car", car), ("other", other)))

        assert error is not None
        assert 'plugin "car" brings: "app-1.8.0.aar" of "androidx.car.app:app:1.8.0", "guava-32.0.1-android.pom"' in error.message
        assert AndroidVerification.explain("BUILD FAILED", (("car", car),)) is None
