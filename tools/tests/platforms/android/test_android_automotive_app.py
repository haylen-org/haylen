from tests.platforms.android.android_fixture import AndroidFixture


class AndroidAutomotiveAppTest:
    def test_joins_the_uses_of_every_plugin_into_one_descriptor_that_the_application_names(self, tmp_path):
        fixture = AndroidFixture(tmp_path)
        app = fixture.app({"plugins": {"audio-player": {}, "car-app": {}}})
        fixture.plugin(app, "audio-player", {"contributions": [{"type": "android.automotiveUses", "platforms": ["android"], "uses": ["media"]}]})
        fixture.plugin(app, "car-app", {"contributions": [{"type": "android.automotiveUses", "platforms": ["android"], "uses": ["template", "media"]}]})

        project = fixture.prepare(fixture.resolve(app)).project

        descriptor = (project / "app" / "src" / "main" / "res" / "xml" / "automotive_app_desc.xml").read_text(encoding="utf-8")
        assert descriptor.splitlines()[2:] == ["<automotiveApp>", '    <uses name="media" />', '    <uses name="template" />', "</automotiveApp>"]
        manifest = (project / "app" / "src" / "main" / "AndroidManifest.xml").read_text(encoding="utf-8")
        application = manifest[manifest.index("<application") : manifest.index("</application>")]
        assert application.count('android:name="com.google.android.gms.car.application"') == 1
        assert 'android:resource="@xml/automotive_app_desc" />' in application

    def test_an_app_whose_plugins_give_no_use_has_no_descriptor(self, tmp_path):
        fixture = AndroidFixture(tmp_path)
        project = fixture.prepare(fixture.resolve(fixture.app({}))).project
        assert not (project / "app" / "src" / "main" / "res" / "xml" / "automotive_app_desc.xml").exists()
        assert "com.google.android.gms.car.application" not in (project / "app" / "src" / "main" / "AndroidManifest.xml").read_text(encoding="utf-8")
