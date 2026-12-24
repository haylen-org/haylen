import zipfile
from collections.abc import Mapping

from haylen.model.build_product import BuildProduct
from haylen.model.product_component import ProductComponent
from haylen.platforms.android.android_apk import AndroidApk
from haylen.platforms.android.android_verifier import AndroidVerifier
from tests.platforms.android.android_fixture import AndroidFixture
from tests.support.native_binaries import NativeBinaries


class AndroidVerifierTest:
    # The libraries that the library of an app of the fixture needs: the system libraries of the fixture SDK and the C library of the toolchain.
    NEEDED = ("libandroid.so", "liblog.so", "libc.so")

    @staticmethod
    def product(fixture: AndroidFixture, app, entries: list[str], libraries: Mapping[str, bytes] | None = None, abis: tuple[str, ...] = ("arm64-v8a", "x86_64")) -> BuildProduct:
        """A built product whose APK holds the entries, each a library that defines the natives of the fixture unless `libraries` gives its bytes."""
        prepared = fixture.prepare(fixture.resolve(app, architectures=abis))
        apk = fixture.tooling.folder / f"app-{len(entries)}-{len(libraries or {})}.apk"
        with zipfile.ZipFile(apk, "w") as archive:
            for entry in entries:
                archive.writestr(entry, (libraries or {}).get(entry, NativeBinaries.elf(AndroidFixture.NATIVES, libraries=AndroidVerifierTest.NEEDED)))
        components = tuple(ProductComponent(target=project.target, path=apk, kind="abi") for project in prepared.product.projects)
        return BuildProduct(prepared=prepared, path=apk, kind="apk", components=components, auxiliary=())

    @staticmethod
    def outcomes(report) -> dict[str, list[tuple[str, str]]]:
        found: dict[str, list[tuple[str, str]]] = {}
        for check in report.checks:
            found.setdefault(check.name, []).append((check.outcome.value, check.detail))
        return found

    def test_every_abi_holds_the_library_of_the_activity_and_the_native_libraries(self, tmp_path, monkeypatch):
        fixture = AndroidFixture(tmp_path)
        app = fixture.app({"native": {"physics": {"cmake": "physics", "platforms": ["android"]}}})
        (app / "physics").mkdir()
        (app / "physics" / "CMakeLists.txt").write_text("", encoding="utf-8")
        monkeypatch.setattr(AndroidApk, "manifest", lambda apk, context: {"activity": {"dev.haylen.HaylenActivity"}})
        verifier = AndroidVerifier(fixture.context)

        whole = AndroidVerifierTest.product(fixture, app, [f"lib/{abi}/lib{name}.so" for abi in ("arm64-v8a", "x86_64") for name in ("haylen-app", "physics")])
        lacking = AndroidVerifierTest.product(fixture, app, ["lib/arm64-v8a/libhaylen-app.so", "lib/arm64-v8a/libphysics.so", "lib/x86_64/libhaylen-app.so"])

        assert verifier.verify(whole).passed
        report = verifier.verify(lacking)
        assert not report.passed
        assert AndroidVerifierTest.outcomes(report)["libraries"] == [("failed", 'The APK lacks the native libraries "lib/x86_64/libphysics.so", which the activity and Lua load.')]

    def test_the_merged_manifest_holds_what_the_engine_and_every_plugin_need(self, tmp_path, monkeypatch):
        fixture = AndroidFixture(tmp_path)
        app = fixture.app({"plugins": {"camera": {}}, "platforms": {"android": {"manifest": {"removedPermissions": ["android.permission.CAMERA"]}}}})
        plugin = fixture.plugin(app, "camera", {"contributions": [{"type": "android.permissions", "platforms": ["android"], "permissions": ["android.permission.CAMERA"]}]})
        manifest = '<manifest xmlns:android="http://schemas.android.com/apk/res/android">\n    <application>\n        <activity android:name=".CameraActivity" />\n        <service android:name="Recorder" />\n    </application>\n</manifest>\n'
        (plugin / "android" / "src" / "main" / "AndroidManifest.xml").write_text(manifest, encoding="utf-8")
        merged = {"activity": {"dev.haylen.HaylenActivity"}}
        monkeypatch.setattr(AndroidApk, "manifest", lambda apk, context: merged)
        product = AndroidVerifierTest.product(fixture, app, [f"lib/{abi}/libhaylen-app.so" for abi in ("arm64-v8a", "x86_64")])

        checks = AndroidVerifierTest.outcomes(AndroidVerifier(fixture.context).verify(product))["manifest"]

        assert checks == [
            (
                "warning",
                'The plugin "camera" needs the permission "android.permission.CAMERA", which "platforms.android.manifest.removedPermissions" of "haylen.json" removes, so the calls that need it answer "unsupported". Keep the permission to use them.',
            ),
            ("failed", 'The plugin "camera" needs the activity "com.haylen.plugins.camera.CameraActivity", which the merged manifest of the built app lacks.'),
            ("failed", 'The plugin "camera" needs the service "com.haylen.plugins.camera.Recorder", which the merged manifest of the built app lacks.'),
        ]

    def test_only_plugin_classes_need_the_provider_that_loads_them(self, tmp_path, monkeypatch):
        fixture = AndroidFixture(tmp_path)
        merged = {"activity": {"dev.haylen.HaylenActivity"}}
        monkeypatch.setattr(AndroidApk, "manifest", lambda apk, context: merged)
        verifier = AndroidVerifier(fixture.context)
        libraries = [f"lib/{abi}/libhaylen-app.so" for abi in ("arm64-v8a", "x86_64")]

        without_class = fixture.app({"plugins": {"links": {}}}, "without-class")
        fixture.plugin(without_class, "links", {})
        product = AndroidVerifierTest.product(fixture, without_class, libraries)
        assert AndroidVerifierTest.outcomes(verifier.verify(product))["manifest"] == [("passed", "The merged manifest holds what the engine and every plugin need.")]

        with_class = fixture.app({"plugins": {"links": {}}}, "with-class")
        fixture.plugin(with_class, "links", {}, "com.haylen.plugins.links.LinksPlugin")
        product = AndroidVerifierTest.product(fixture, with_class, libraries)
        assert AndroidVerifierTest.outcomes(verifier.verify(product))["manifest"] == [
            ("failed", 'Starting the plugin classes "com.haylen.plugins.links.LinksPlugin" needs the provider "dev.haylen.HaylenPluginProvider", which the merged manifest of the built app lacks.')
        ]

    def test_the_library_of_the_activity_defines_every_native_method_of_the_engine_for_every_abi(self, tmp_path, monkeypatch):
        fixture = AndroidFixture(tmp_path)
        app = fixture.app({})
        monkeypatch.setattr(AndroidApk, "manifest", lambda apk, context: {"activity": {"dev.haylen.HaylenActivity"}})
        verifier = AndroidVerifier(fixture.context)
        abis = ("arm64-v8a", "armeabi-v7a")
        entries = [f"lib/{abi}/libhaylen-app.so" for abi in abis]

        whole = {"lib/armeabi-v7a/libhaylen-app.so": NativeBinaries.elf(AndroidFixture.NATIVES, wide=False, libraries=AndroidVerifierTest.NEEDED)}
        assert AndroidVerifierTest.outcomes(verifier.verify(AndroidVerifierTest.product(fixture, app, entries, whole, abis)))["natives"] == [
            ("passed", 'The library "libhaylen-app.so" defines the JNI functions of every native method of the engine for "arm64-v8a", "armeabi-v7a".')
        ]

        # A library whose link leaves out the JNI functions of the runtime still needs them and defines only the entry of GameActivity.
        dropped = {
            "lib/armeabi-v7a/libhaylen-app.so": NativeBinaries.elf(
                ["Java_com_google_androidgamesdk_GameActivity_initializeNativeCode"], needed=AndroidFixture.NATIVES, wide=False, libraries=AndroidVerifierTest.NEEDED
            )
        }
        report = verifier.verify(AndroidVerifierTest.product(fixture, app, entries, dropped, abis))
        assert not report.passed
        assert AndroidVerifierTest.outcomes(report)["natives"] == [
            (
                "failed",
                'The library "lib/armeabi-v7a/libhaylen-app.so" lacks the JNI functions of 2 native methods of the engine, such as "JNI_OnLoad", "dev.haylen.HaylenActivity.nativeTelevision", so the app crashes as soon as Java calls one. Build the app again, and the engine SDK with "haylen sdk build --target android" when the library still lacks them.',
            )
        ]

    def test_the_library_of_a_lua_app_needs_exactly_the_system_libraries_that_the_engine_lists(self, tmp_path, monkeypatch):
        fixture = AndroidFixture(tmp_path)
        monkeypatch.setattr(AndroidApk, "manifest", lambda apk, context: {"activity": {"dev.haylen.HaylenActivity"}})
        app = fixture.app({})
        verifier = AndroidVerifier(fixture.context)
        entry = "lib/arm64-v8a/libhaylen-app.so"

        listed = AndroidVerifierTest.product(fixture, app, [entry], abis=("arm64-v8a",))
        assert AndroidVerifierTest.outcomes(verifier.verify(listed))["systemLibraries"] == [("passed", 'The library "libhaylen-app.so" needs the system libraries that the engine lists for Android.')]

        unused = AndroidVerifierTest.product(fixture, app, [entry], {entry: NativeBinaries.elf(AndroidFixture.NATIVES, libraries=("libandroid.so", "libc.so"))}, ("arm64-v8a",))
        [(outcome, detail)] = AndroidVerifierTest.outcomes(verifier.verify(unused))["systemLibraries"]
        assert outcome == "failed"
        assert detail.startswith('The engine links "liblog.so" on Android, while "lib/arm64-v8a/libhaylen-app.so" of `')

        unlisted = AndroidVerifierTest.product(
            fixture, app, [entry, entry.replace("arm64-v8a", "x")], {entry: NativeBinaries.elf(AndroidFixture.NATIVES, libraries=(*AndroidVerifierTest.NEEDED, "libmediandk.so"))}, ("arm64-v8a",)
        )
        [(outcome, detail)] = AndroidVerifierTest.outcomes(verifier.verify(unlisted))["systemLibraries"]
        assert outcome == "failed"
        assert 'of "arm64-v8a" needs "libmediandk.so", which "HAYLEN_ANDROID_LIBRARIES"' in detail

    def test_the_library_of_a_cpp_app_may_need_system_libraries_of_its_own_code(self, tmp_path, monkeypatch):
        fixture = AndroidFixture(tmp_path)
        monkeypatch.setattr(AndroidApk, "manifest", lambda apk, context: {"activity": {"dev.haylen.HaylenActivity"}})
        entry = "lib/arm64-v8a/libhaylen-app.so"
        app = fixture.app({"kind": "cpp", "cpp": {"sources": ["src"]}})
        (app / "src").mkdir()
        (app / "src" / "App.cpp").write_text("", encoding="utf-8")
        product = AndroidVerifierTest.product(fixture, app, [entry], {entry: NativeBinaries.elf(AndroidFixture.NATIVES, libraries=(*AndroidVerifierTest.NEEDED, "libcamera2ndk.so"))}, ("arm64-v8a",))
        assert AndroidVerifierTest.outcomes(AndroidVerifier(fixture.context).verify(product))["systemLibraries"][0][0] == "passed"
