from haylen.core.host import Host
from haylen.toolchains.android_ndk import AndroidNdk
from haylen.toolchains.android_sdk import AndroidSdk


class AndroidSdkTest:
    """The checks of the Android SDK name the package of the SDK Manager that installs each pinned part, whether the part is there or missing, since continuous integration installs exactly the packages that "doctor" lists."""

    def test_the_missing_parts_name_the_packages_that_install_them(self, tmp_path):
        sdk = AndroidSdk({"ANDROID_HOME": str(tmp_path)})

        ndk = AndroidNdk(sdk).status()
        platform = sdk.platform_status(37, 2)
        adb = sdk.status()[1]

        assert (ndk.package, platform.package, adb.package) == (f"ndk/{AndroidNdk.VERSION}", "platforms/android-37.2", "platform-tools")
        assert not ndk.ready
        assert platform.problem == 'The Android platform 37.2 is not installed. Install it with the SDK Manager of Android Studio or with "android sdk install platforms/android-37.2".'
        assert not adb.ready

    def test_the_installed_parts_are_ready_with_their_packages(self, tmp_path):
        (tmp_path / "ndk" / AndroidNdk.VERSION).mkdir(parents=True)
        (tmp_path / "platforms" / "android-37.2").mkdir(parents=True)
        (tmp_path / "platforms" / "android-37.2" / "android.jar").write_bytes(b"")
        (tmp_path / "platform-tools").mkdir()
        (tmp_path / "platform-tools" / Host.executable("adb")).write_bytes(b"")
        sdk = AndroidSdk({"ANDROID_HOME": str(tmp_path)})

        statuses = [AndroidNdk(sdk).status(), sdk.platform_status(37, 2), sdk.status()[1]]

        assert [(status.ready, status.package) for status in statuses] == [(True, f"ndk/{AndroidNdk.VERSION}"), (True, "platforms/android-37.2"), (True, "platform-tools")]
        assert statuses[1].describe()["version"] == "37.2"
