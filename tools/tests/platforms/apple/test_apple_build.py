import json
import plistlib

import pytest

from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.model.build_product import BuildProduct
from haylen.model.launch_request import LaunchRequest
from haylen.model.merged_contribution import MergedContribution
from haylen.model.product_component import ProductComponent
from haylen.model.verification_check import VerificationCheck
from haylen.native.linked_library_list import LinkedLibraryList
from haylen.pipeline.product_record import ProductRecord
from haylen.platforms.apple.app_bundle import AppBundle
from haylen.platforms.apple.apple_backend import AppleBackend
from haylen.platforms.apple.apple_launcher import AppleLauncher
from haylen.platforms.apple.apple_platform import ApplePlatform
from haylen.platforms.apple.apple_project import AppleProject
from haylen.platforms.apple.apple_verifier import AppleVerifier
from haylen.platforms.apple.info_plist_keys import InfoPlistKeys
from haylen.toolchains.apple_devices import AppleDevices
from tests.platforms.apple.apple_fixture import AppleFixture


class AppleBuildTest:
    """What the Apple backend reads of built apps and of this Mac: the verification of an app bundle against what the engine and its plugins need, the list of static native libraries, the simulators and devices, and the lines of the launcher of simulators."""

    CAR_ROLE = "CPTemplateApplicationSceneSessionRoleApplication"
    LISTING = "\n".join(
        [
            "App.app/App (architecture x86_64):",
            "Contents of (__TEXT,__objc_classname) section",
            "000000010128a820  StorePlugin",
            "000000010128a837  _TtC9HaylenApp9AppBridge",
            "000000010128a841  StoreSceneDelegate",
            "000000010128a84d  ",
            "App.app/App (architecture arm64):",
            "Contents of (__TEXT,__objc_classname) section",
            "0000000100f0a820  StorePlugin",
        ]
    )

    @pytest.fixture
    def apple(self, tmp_path, monkeypatch) -> AppleFixture:
        return AppleFixture(tmp_path, monkeypatch)

    def test_release_builds_find_plugin_classes_by_their_runtime_names(self):
        assert AppBundle.class_names(AppleBuildTest.LISTING) == {"StorePlugin", "StoreSceneDelegate", "_TtC9HaylenApp9AppBridge"}

    def built(self, apple: AppleFixture, info: dict, linked: str, classes: str) -> BuildProduct:
        app = apple.app({"plugins": {"store": {}}})
        contributions = [
            {"type": "apple.scene", "platforms": ["ios"], "role": AppleBuildTest.CAR_ROLE, "delegateClass": "StoreSceneDelegate", "sceneClass": "CPTemplateApplicationScene"},
            {"type": "apple.framework", "platforms": ["ios"], "name": "StoreKit.framework"},
            {"type": "apple.infoPlist", "platforms": ["ios"], "values": {"NSCameraUsageDescription": "Scans codes.", "Store": "$(HAYLEN_BUNDLE_IDENTIFIER)"}},
        ]
        apple.plugin(app, "store", {"platforms": ["ios"], "parts": {"lua": {}, "apple": {"class": "StorePlugin"}}, "contributions": contributions})
        prepared = apple.prepare(app)
        bundle = apple.folder / "Test App.app"
        bundle.mkdir()
        (bundle / "Info.plist").write_bytes(plistlib.dumps({"CFBundleExecutable": "Test App", "CFBundleIdentifier": "com.haylen.app.tests", **info}))
        (bundle / "Test App").write_text("", encoding="utf-8")
        (bundle / "PrivacyInfo.xcprivacy").write_bytes((apple.sdk.folder / "PrivacyInfo.xcprivacy").read_bytes())
        architectures = " ".join(sorted({project.target.architecture for project in prepared.product.projects}))
        answers = {"lipo": f"{architectures}\n", "otool -L": linked, "otool -v": classes, "codesign": "", "segedit": ""}
        apple.recorded.answer = lambda command: next(answer for key, answer in answers.items() if " ".join(command).startswith(key))
        components = tuple(ProductComponent(target=project.target, path=bundle / "Test App", kind="code") for project in prepared.product.projects)
        return BuildProduct(prepared=prepared, path=bundle, kind="app", components=components, auxiliary=())

    def complete(self, apple: AppleFixture) -> BuildProduct:
        info = {
            "UIApplicationSceneManifest": {
                "UIApplicationSupportsMultipleScenes": True,
                "UISceneConfigurations": {
                    AppleBuildTest.CAR_ROLE: [{"UISceneConfigurationName": "store", "UISceneDelegateClassName": "StoreSceneDelegate", "UISceneClassName": "CPTemplateApplicationScene"}]
                },
            },
            "UISupportedInterfaceOrientations": list(InfoPlistKeys.PHONE_ORIENTATIONS["landscape"]),
            "UISupportedInterfaceOrientations~ipad": list(InfoPlistKeys.PAD_ORIENTATIONS),
            "CADisableMinimumFrameDurationOnPhone": True,
            "UIStatusBarHidden": True,
        }
        info |= {"NSCameraUsageDescription": "Reworded.", "Store": "com.haylen.app.tests"}
        linked = "Test App:\n\t/System/Library/Frameworks/UIKit.framework/UIKit (compat)\n\t/System/Library/Frameworks/Metal.framework/Metal (compat)\n\t/System/Library/Frameworks/StoreKit.framework/StoreKit (compat)\n"
        return self.built(apple, info, linked, AppleBuildTest.LISTING)

    def test_an_app_with_every_part_passes_the_verification(self, apple):
        report = AppleVerifier(apple.context).verify(self.complete(apple), ApplePlatform.named("ios-simulator"))
        assert report.failures == ()

    def test_the_backend_verifies_and_runs_a_build_for_the_platform_of_its_target(self, apple, monkeypatch):
        product = self.complete(apple)
        launched = []
        monkeypatch.setattr(AppleLauncher, "run", lambda launcher, built, launch, target: launched.append((built, launch, target)))
        launch = LaunchRequest(None, False, "127.0.0.1", 0, 0, {})

        assert apple.backend.verify(product).failures == ()
        apple.backend.run(product, launch)
        assert launched == [(product, launch, ApplePlatform.named("ios-simulator"))]

    def test_the_last_build_loads_with_the_xcode_project_of_the_build_folder_and_passes_the_verification(self, apple):
        built = self.complete(apple)
        ProductRecord.save(built)
        product = ProductRecord.load(built.prepared.product, AppleBackend.NAME)

        assert product.prepared.project == built.prepared.folders.build / AppleProject.XCODE_PROJECT
        assert product.prepared.state == built.prepared.state
        assert (product.path, product.components) == (built.path, built.components)
        report = AppleVerifier(apple.context).verify(product, ApplePlatform.named("ios-simulator"))
        assert report.failures == ()

    def test_the_verification_names_what_a_built_app_lacks(self, apple):
        product = self.built(apple, {"UIStatusBarHidden": True}, "Test App:\n", "")
        report = AppleVerifier(apple.context).verify(product, ApplePlatform.named("ios-simulator"))
        failed = {check.name: check.detail for check in report.checks if check.outcome is VerificationCheck.Outcome.FAILED}
        assert '"StoreKit.framework" of the plugin "store"' in failed["frameworks"]
        assert '"StorePlugin" of the plugin "store"' in failed["classes"]
        assert '"StoreSceneDelegate" of the plugin "store"' in failed["scenes"]
        assert '"NSCameraUsageDescription"' in failed["infoPlist"]
        assert '"UIApplicationSceneManifest"' in failed["infoPlist"]

    def test_an_app_with_intents_names_their_framework(self, apple):
        product = self.built(apple, {}, "Test App:\n\t/System/Library/Frameworks/AppIntents.framework/AppIntents (compat)\n", "")
        report = AppleVerifier(apple.context).verify(product, ApplePlatform.named("ios-simulator"))
        failed = {check.name: check.detail for check in report.checks if check.outcome is VerificationCheck.Outcome.FAILED}
        assert 'The app uses "AppIntents.framework", which no plugin names, so the system finds none of its intents.' in failed["appIntents"]

    def test_the_verification_checks_the_identity_of_the_watch_app_that_the_app_embeds(self, apple):
        product = self.complete(apple)
        app = product.prepared.product.app
        bundle = AppBundle(apple.context, product.path, False)
        verifier = AppleVerifier(apple.context)
        assert "does not embed the watch app" in verifier.watch_app(bundle, "Watch", app).detail

        watch = product.path / "Watch" / "Watch.app"
        watch.mkdir(parents=True)
        info = {"CFBundleIdentifier": f"{app.identifier}.watchkitapp", "WKCompanionAppBundleIdentifier": app.identifier, "CFBundleShortVersionString": app.version, "CFBundleVersion": "70"}
        (watch / "Info.plist").write_bytes(plistlib.dumps(info))
        assert f'"CFBundleVersion" is "70" instead of "{app.build}"' in verifier.watch_app(bundle, "Watch", app).detail
        (watch / "Info.plist").write_bytes(plistlib.dumps(info | {"CFBundleVersion": str(app.build)}))
        assert verifier.watch_app(bundle, "Watch", app).outcome is VerificationCheck.Outcome.PASSED

    def test_the_verification_checks_the_identity_of_the_app_clip_that_the_app_embeds(self, apple):
        product = self.complete(apple)
        resolved = product.prepared.product
        app = resolved.app
        bundle = AppBundle(apple.context, product.path, False)
        verifier = AppleVerifier(apple.context)
        variant = MergedContribution("appVariant", {"content": ["menu"], "invocations": ["digital"]}, ("clip",), ("plugin.json",), (product.path,))
        assert "does not embed its App Clip" in verifier.app_clip(bundle, variant, resolved)[0].detail

        clip = product.path / "AppClips" / "AppClip.app"
        clip.mkdir(parents=True)
        info = {"CFBundleIdentifier": f"{app.identifier}.Clip", "CFBundleShortVersionString": app.version, "CFBundleVersion": str(app.build)}
        (clip / "Info.plist").write_bytes(plistlib.dumps(info))
        assert 'its Info.plist lacks "NSAppClip"' in verifier.app_clip(bundle, variant, resolved)[0].detail
        (clip / "Info.plist").write_bytes(plistlib.dumps(info | {"NSAppClip": {}}))
        assert [check.outcome for check in verifier.app_clip(bundle, variant, resolved)] == [VerificationCheck.Outcome.PASSED]

    def test_the_apps_of_uikit_choose_to_link_a_library_statically(self, apple):
        # Scripts see Mac Catalyst and visionOS as iOS, so a library that an iOS app links statically links into their apps the same way.
        files = {platform: "native/libvendor.a" for platform in ("ios", "tvos", "catalyst", "visionos", "macos")}
        app = apple.app({"native": {"vendor": {"files": files, "link": "static", "symbols": ["vendor_open"]}}})
        (app / "native").mkdir()
        (app / "native" / "libvendor.a").write_text("archive", encoding="utf-8")
        for target in ("ios-simulator", "catalyst", "tvos-simulator", "visionos-simulator"):
            assert apple.resolve(app, target).primary.native_libraries[0].static

        with pytest.raises(InvalidManifestError) as raised:
            apple.resolve(app, "macos")
        assert raised.value.message == (
            'The native library "vendor" of "app" links statically, which only the apps of iOS, Mac Catalyst, tvOS and visionOS and the apps of targets that load no dynamic library do, and the apps of "macos" load it dynamically. Leave "macos" out of its platforms, or make it dynamic.'
        )

    def test_static_libraries_link_into_the_app_with_their_list(self, apple):
        app = apple.app({"native": {"vendor": {"files": {"ios": "native/libvendor.a"}, "link": "static", "symbols": ["vendor_open"]}}})
        (app / "native").mkdir()
        (app / "native" / "libvendor.a").write_text("archive", encoding="utf-8")
        prepared = apple.prepare(app)
        target = AppleFixture.spec(prepared)["targets"]["App"]
        assert target["settings"]["base"]["OTHER_LDFLAGS"] == ["$(inherited)", f'"{app / "native" / "libvendor.a"}"']
        assert {"path": str(prepared.folders.project / LinkedLibraryList.FILE)} in target["sources"]
        assert 'libraries.addLinked("vendor", {{"vendor_open", reinterpret_cast<void*>(&vendor_open)}});' in (prepared.folders.project / LinkedLibraryList.FILE).read_text(encoding="utf-8")

    def test_the_engine_parts_of_the_plugins_link_into_the_app_with_their_list(self, apple):
        app = apple.app({"plugins": {"camera-kit": {}}})
        camera = apple.plugin(app, "camera-kit", {"platforms": ["ios"], "parts": {"lua": {}, "engine": {"cmake": "engine", "entry": "haylen_plugin_camera_kit"}}})
        (camera / "engine").mkdir()
        (camera / "engine" / "CMakeLists.txt").write_text("", encoding="utf-8")

        prepared = apple.prepare(app)
        target = AppleFixture.spec(prepared)["targets"]["App"]
        commands = [[str(part) for part in command] for command in apple.recorded.commands]

        configures = [command for command in commands if command[:3] == ["cmake", "-S", str(camera.resolve() / "engine")]]
        assert configures and all("-DBUILD_SHARED_LIBS=OFF" in command for command in configures)
        assert any(command[:2] == ["cmake", "--build"] and "haylen-plugin-camera-kit" in command for command in commands)
        joined = prepared.folders.build / "engine-parts" / "camera-kit" / "libhaylen-plugin-camera-kit.a"
        assert any(command[0] == "lipo" and command[-1] == str(joined) for command in commands)
        assert f'"{joined}"' in target["settings"]["base"]["OTHER_LDFLAGS"]
        assert {"path": str(prepared.folders.project / "HaylenAppPlugins.cpp")} in target["sources"]
        assert '{"camera-kit", &haylen_plugin_camera_kit}' in (prepared.folders.project / "HaylenAppPlugins.cpp").read_text(encoding="utf-8")

    def test_an_engine_part_reaches_xcode_with_the_static_libraries_that_it_links(self, apple):
        app = apple.app({"plugins": {"camera-kit": {}}})
        camera = apple.plugin(app, "camera-kit", {"platforms": ["ios"], "parts": {"lua": {}, "engine": {"cmake": "engine", "entry": "haylen_plugin_camera_kit"}}})
        (camera / "engine").mkdir()
        (camera / "engine" / "CMakeLists.txt").write_text("", encoding="utf-8")
        apple.archives = ("libhaylen-plugin-camera-kit.a", "libcamera-codec.a")

        prepared = apple.prepare(app)
        folder = prepared.folders.build / "engine-parts" / "camera-kit"
        joined = []
        for project in prepared.product.projects:
            output = folder / project.target.architecture / "out"
            library = output / "joined" / "libhaylen-plugin-camera-kit.a"
            assert any(
                command[:2] == ["xcrun", "libtool"] and command[-3:] == [str(library), str(output / "libhaylen-plugin-camera-kit.a"), str(output / "libcamera-codec.a")]
                for command in apple.recorded.commands
            )
            joined.append(str(library))

        assert ["lipo", "-create", *joined, "-output", str(folder / "libhaylen-plugin-camera-kit.a")] in apple.recorded.commands

    def test_dynamic_libraries_embed_without_linking(self, apple):
        app = apple.app({"native": {"vendor": {"files": {"macos": "native/libvendor.dylib"}}}})
        (app / "native").mkdir()
        (app / "native" / "libvendor.dylib").write_text("library", encoding="utf-8")
        target = AppleFixture.spec(apple.prepare(app, "macos"))["targets"]["App"]
        assert {"framework": str(app / "native" / "libvendor.dylib"), "embed": True, "link": False, "codeSign": True} in target["dependencies"]

    def test_simulators_and_paired_watches_list_with_their_system_version_and_targets(self, apple):
        kinds = "com.apple.CoreSimulator.SimDeviceType"
        simulators = {
            "devices": {
                "com.apple.CoreSimulator.SimRuntime.iOS-26-0": [{"udid": "A", "name": "iPhone 17e", "state": "Booted", "deviceTypeIdentifier": f"{kinds}.iPhone-17e"}],
                "com.apple.CoreSimulator.SimRuntime.iOS-27-2-iPhone19-4": [{"udid": "C", "name": "iPad (A16)", "state": "Shutdown", "deviceTypeIdentifier": f"{kinds}.iPad-A16"}],
                "com.apple.CoreSimulator.SimRuntime.xrOS-26-0": [{"udid": "B", "name": "Apple Vision Pro", "state": "Shutdown", "deviceTypeIdentifier": f"{kinds}.Apple-Vision-Pro-4K"}],
                "com.apple.CoreSimulator.SimRuntime.watchOS-26-0": [
                    {"udid": "W", "name": "Apple Watch Series 11", "state": "Shutdown", "deviceTypeIdentifier": f"{kinds}.Apple-Watch-Series-11-46mm"},
                    {"udid": "U", "name": "Apple Watch SE", "state": "Shutdown", "deviceTypeIdentifier": f"{kinds}.Apple-Watch-SE-44mm"},
                ],
            }
        }
        pairs = {"pairs": {"P": {"watch": {"udid": "W", "name": "Apple Watch Series 11", "state": "Shutdown"}, "phone": {"udid": "A", "name": "iPhone 17e", "state": "Booted"}}}}
        apple.recorded.answer = lambda command: json.dumps(pairs if "pairs" in command else simulators)
        found = AppleDevices(apple.context).simulators()
        assert [(device.identifier, device.system, device.version, device.state, device.targets) for device in found] == [
            ("A", "iOS", "26.0", "booted", ("ios-simulator",)),
            ("C", "iPadOS", "27.2", "shutdown", ("ios-simulator",)),
            ("B", "visionOS", "26.0", "shutdown", ("visionos-simulator",)),
            ("W", "watchOS", "26.0", "shutdown", ()),
        ]
        assert [command[:4] for command in apple.recorded.commands] == [["xcrun", "simctl", "list", "devices"], ["xcrun", "simctl", "list", "pairs"]]

    def test_the_launcher_of_simulators_leaves_out_its_own_lines(self):
        assert AppleLauncher.simulator_line("com.haylen.app.tests", "com.haylen.app.tests: 4242") is None
        assert AppleLauncher.simulator_line("com.haylen.app.tests", "Child process terminated with signal 15: Terminated") is None
        assert AppleLauncher.simulator_line("com.haylen.app.tests", "Hello") == "Hello"

    def test_the_launcher_of_devices_keeps_only_the_records_of_the_engine(self):
        engine = "2026-11-18 12:48:57.067933-0300 Haylen Tests[2085:131844] [haylen] [2026-11-18 12:48:57.067] [info] The app draws through metal."
        system = "2026-11-18 12:48:57.018319-0300 Haylen Tests[2085:131844] [Assert] -[UIApplication setStatusBarHidden:] API has been deprecated."
        uncategorized = "2026-11-18 12:48:57.018319-0300 Haylen Tests[2085:131844] A record without a category."
        assert AppleLauncher.device_line(engine) == "[2026-11-18 12:48:57.067] [info] The app draws through metal."
        assert AppleLauncher.device_line(system) is None
        assert AppleLauncher.device_line(uncategorized) is None
        assert AppleLauncher.device_line("Launched application with com.haylen.app.tests bundle identifier.") == "Launched application with com.haylen.app.tests bundle identifier."
        assert AppleLauncher.device_line("stack traceback:") == "stack traceback:"
