from haylen.model.prebuild_request import PrebuildRequest
from haylen.platforms.apple.apple_prebuild import ApplePrebuild
from tests.platforms.apple.apple_fixture import AppleFixture


class ApplePrebuildTest:
    """The prebuilt engine part of a plugin holds everything that it calls, since the app that links it never sees the CMake project of the plugin."""

    def test_the_object_of_the_part_takes_the_static_libraries_that_the_part_links(self, tmp_path, monkeypatch):
        apple = AppleFixture(tmp_path, monkeypatch)
        apple.archives = ("libhaylen-plugin-camera-kit.a", "libcamera-codec.a")
        apple.recorded.answer = lambda command: "_haylen_plugin_camera_kit T 0 0\n" if "nm" in command else "27.0\n"
        project = apple.resolve(apple.app({}), "ios").primary
        request = PrebuildRequest(
            id="camera-kit",
            entries=("haylen_plugin_camera_kit",),
            plugin=tmp_path / "camera-kit",
            source=tmp_path / "camera-kit" / "engine",
            target="ios",
            architectures=((project.target, project.sdk),),
            folder=tmp_path / "work",
            output=tmp_path / "output",
        )

        ApplePrebuild(apple.context).build(request)

        output = tmp_path / "work" / "arm64" / "out"
        link = next(command for command in apple.recorded.commands if command[:2] == ["xcrun", "ld"])
        place = link.index("-force_load")
        assert link[place + 1 : place + 3] == [str(output / "libhaylen-plugin-camera-kit.a"), str(output / "libcamera-codec.a")]
