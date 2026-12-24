import re

import pytest

from haylen.core.errors.build_error import BuildError
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.errors.missing_keys_error import MissingKeysError
from haylen.model.signing_request import SigningRequest
from haylen.platforms.android.android_signing_key import AndroidSigningKey
from haylen.platforms.android.java_properties import JavaProperties
from tests.platforms.android.android_fixture import AndroidFixture


class AndroidSigningKeyTest:
    def test_properties_name_the_keystore_next_to_them_and_escape_the_values(self):
        lines = AndroidSigningKey.properties("release", "upload", "pa=ss✓").splitlines()

        assert lines[0].startswith("# ")
        assert lines[1:] == ["storeFile=release.jks", "storePassword=pa=ss\\u2713", "keyAlias=upload", "keyPassword=pa=ss\\u2713"]

    def test_values_survive_as_ascii_with_escapes(self):
        assert JavaProperties.escape("Ilha Tropical ✓\\n") == "Ilha Tropical \\u2713\\\\n"
        assert JavaProperties.read(f"# A comment.\nkeyPassword={JavaProperties.escape('pä\\ss😀 ')}\n") == {"keyPassword": "pä\\ss😀 "}, "A value keeps its trailing spaces, as Java reads it."

    def test_the_gradle_properties_that_a_person_wrote_read_as_java_reads_them(self):
        written = "org.gradle.jvmargs=-Xmx4g \\\n    -Dfile.encoding=UTF-8\norg.gradle.java.home=C:\\Users\\jdk\n! A comment.\nhaylen.release.storeFile : C\\:\\\\keys\\\\upload.jks\nhaylen.release.keyAlias upload\n"
        assert JavaProperties.read(written) == {
            "org.gradle.jvmargs": "-Xmx4g -Dfile.encoding=UTF-8",
            "org.gradle.java.home": "C:Usersjdk",
            "haylen.release.storeFile": "C:\\keys\\upload.jks",
            "haylen.release.keyAlias": "upload",
        }

    def test_the_key_comes_from_the_app_then_the_gradle_home_then_the_environment(self, tmp_path):
        app = tmp_path / "app"
        files = AndroidSigningKey.files(app, "release")
        files["properties"].parent.mkdir(parents=True)
        files["properties"].write_text(AndroidSigningKey.properties("release", "upload", "secret"), encoding="utf-8")
        variables = {"HAYLEN_RELEASE_STORE_FILE": "keys/ci.jks", "HAYLEN_RELEASE_STORE_PASSWORD": "store", "HAYLEN_RELEASE_KEY_ALIAS": "ci", "HAYLEN_RELEASE_KEY_PASSWORD": "key"}

        own = AndroidSigningKey.release(app, {**variables, "HOME": str(tmp_path / "home")})
        assert (own.store_file, own.store_password, own.key_alias) == (files["keystore"], "secret", "upload")

        files["properties"].unlink()
        home = tmp_path / "gradle-home"
        home.mkdir()
        (home / "gradle.properties").write_text("haylen.release.storeFile=keys/home.jks\nhaylen.release.storePassword=home\nhaylen.release.keyAlias=upload\n", encoding="utf-8")
        mixed = AndroidSigningKey.release(app, {**variables, "GRADLE_USER_HOME": str(home)})
        assert (mixed.store_file, mixed.store_password, mixed.key_alias, mixed.key_password) == (app / "keys" / "home.jks", "home", "upload", "key")

        given = AndroidSigningKey.release(app, {**variables, "GRADLE_USER_HOME": str(tmp_path / "empty")})
        assert given.environment() == {**variables, "HAYLEN_RELEASE_STORE_FILE": str(app / "keys" / "ci.jks")}

    def test_a_release_without_a_key_stops_with_the_ways_to_give_one(self, tmp_path):
        with pytest.raises(MissingKeysError, match=re.escape('needs the upload key of the app. Create it with "haylen app sign --target android --kind release"')):
            AndroidSigningKey.release(tmp_path / "app", {"GRADLE_USER_HOME": str(tmp_path / "empty")})

    @pytest.mark.parametrize("empty", [{}, {"HAYLEN_DEBUG_KEY_ALIAS": ""}])
    def test_a_key_with_part_of_its_values_stops_with_the_ones_it_lacks(self, tmp_path, empty):
        environment = {"GRADLE_USER_HOME": str(tmp_path / "empty"), "HAYLEN_DEBUG_STORE_FILE": "debug.jks", "HAYLEN_DEBUG_STORE_PASSWORD": "secret", "HAYLEN_DEBUG_KEY_PASSWORD": "secret", **empty}
        with pytest.raises(MissingKeysError, match=re.escape('Give the Gradle property or the environment variable "haylen.debug.keyAlias" or "HAYLEN_DEBUG_KEY_ALIAS".')):
            AndroidSigningKey.find(tmp_path / "app", "debug", environment)

    def test_gradle_receives_only_the_keys_that_the_build_signs_with(self, tmp_path):
        empty_secrets = {AndroidSigningKey.variable("release", name): "" for name in AndroidSigningKey.VARIABLES}
        debug = AndroidSigningKey("debug", tmp_path / "debug.jks", "secret", "upload", "secret")

        assert AndroidSigningKey.build_environment({"PATH": "/bin", **empty_secrets}, [debug]) == {"PATH": "/bin", **debug.environment()}

    def test_a_key_stays_when_keytool_makes_no_new_one(self, tmp_path, monkeypatch):
        fixture = AndroidFixture(tmp_path)
        app = fixture.app({})
        files = AndroidSigningKey.files(app, "release")
        files["keystore"].parent.mkdir(parents=True)
        for path in files.values():
            path.write_bytes(b"old")

        def refuse(command, **options):
            raise BuildError("The name of the certificate is no distinguished name.")

        monkeypatch.setattr(fixture.context.process, "run", refuse)
        monkeypatch.setattr("haylen.toolchains.java.Java.tool", lambda java, name: tmp_path / name)
        with pytest.raises(BuildError):
            fixture.backend.sign(SigningRequest(app, "release", {"force": "true", "name": "My Company"}))

        assert sorted(files["keystore"].parent.iterdir()) == sorted(files.values())
        assert {path.read_bytes() for path in files.values()} == {b"old"}

    def test_a_short_password_or_an_existing_key_stops_before_anything_changes(self, tmp_path):
        fixture = AndroidFixture(tmp_path)
        app = fixture.app({})

        with pytest.raises(InvalidOptionError, match="at least 6 characters"):
            fixture.backend.sign(SigningRequest(app, "release", {"password": "short"}))
        assert not (app / "platform").exists()

        keystore = AndroidSigningKey.files(app, "release")["keystore"]
        keystore.parent.mkdir(parents=True)
        keystore.write_bytes(b"key")
        for force in ({}, {"force": "false"}):
            with pytest.raises(InvalidOptionError, match=r'already has a release key.*"--option force=true"'):
                fixture.backend.sign(SigningRequest(app, "release", force))
        with pytest.raises(InvalidOptionError, match=re.escape('The option "force" is "true" or "false", not "yes".')):
            fixture.backend.sign(SigningRequest(app, "release", {"force": "yes"}))
        assert keystore.read_bytes() == b"key"
        with pytest.raises(InvalidOptionError, match='signs with a "release" or a "debug" key'):
            fixture.backend.sign(SigningRequest(app, "store", {}))
