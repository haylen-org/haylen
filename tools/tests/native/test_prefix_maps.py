from pathlib import Path
from types import SimpleNamespace

from haylen.model.configuration import Configuration
from haylen.model.product_folders import ProductFolders
from haylen.native.prefix_maps import PrefixMaps
from haylen.platforms.apple.apple_build_settings import AppleBuildSettings


class PrefixMapsTest:
    """The compiles of an app that the native tools of a backend make name the folders of the machine by fixed names, the deepest folder winning over the folders around it, in the order that each compiler reads its maps."""

    def maps(self, tmp_path: Path) -> PrefixMaps:
        """The maps of an app whose folder holds one plugin and whose other plugin lies outside it."""
        app = tmp_path / "app"
        plugins = (SimpleNamespace(id="store", folder=app / "plugins" / "store"), SimpleNamespace(id="ads", folder=tmp_path / "shared" / "ads"))
        primary = SimpleNamespace(sdk=SimpleNamespace(manifest=SimpleNamespace(folder=tmp_path / "sdk")), plugins=plugins)
        product = SimpleNamespace(app=SimpleNamespace(folder=app), primary=primary)
        for folder in (app / "plugins" / "store", tmp_path / "shared" / "ads", tmp_path / "sdk"):
            folder.mkdir(parents=True)
        return PrefixMaps.of(product, ProductFolders(tmp_path / "build" / "ios-release"))

    def test_clang_takes_the_deepest_folder_last_since_its_last_map_wins(self, tmp_path: Path):
        root = tmp_path.resolve().as_posix()
        flags = self.maps(tmp_path).clang(tmp_path / "build" / "ios-release" / "build")

        assert flags[0] == f"-fdebug-prefix-map={(tmp_path / 'build' / 'ios-release' / 'build').as_posix()}=."
        assert flags.index(f"-ffile-prefix-map={root}/app/=app/") < flags.index(f"-ffile-prefix-map={root}/app/plugins/store/=plugins/store/")
        assert f"-ffile-prefix-map={root}/shared/ads/=plugins/ads/" in flags
        assert f"-ffile-prefix-map={root}/sdk/=sdk/" in flags

    def test_swift_takes_the_deepest_folder_first_since_its_first_map_wins(self, tmp_path: Path):
        root = tmp_path.resolve().as_posix()
        options = self.maps(tmp_path).swift()

        assert options[:3] == ["-file-compilation-dir", ".", "-prefix-serialized-debugging-options"]
        assert options.index(f"{root}/app/plugins/store=plugins/store") < options.index(f"{root}/app=app")
        assert options[options.index(f"{root}/build/ios-release=build") - 1] == "-file-prefix-map"

    def test_cmake_maps_the_build_tree_of_the_project_and_the_toolchain_and_leaves_msvc_alone(self, tmp_path: Path):
        maps = self.maps(tmp_path)
        text = maps.cmake(toolchain=False)

        assert "if(NOT MSVC)" in text
        assert '"-fdebug-prefix-map=${CMAKE_BINARY_DIR}=."' in text
        assert f"[[-ffile-prefix-map={tmp_path.resolve().as_posix()}/app/plugins/store/=plugins/store/]]" in text
        assert "haylen_toolchain_prefix_maps" not in text
        # A project that found the CMake package of the SDK, such as the native project of Android, also maps the folder of its toolchain.
        assert "haylen_toolchain_prefix_maps(toolchain_maps)\n  add_compile_options(${toolchain_maps} " in maps.cmake(toolchain=True)

    def test_xcode_takes_the_maps_on_its_command_line_over_the_flags_of_the_targets(self, tmp_path: Path):
        maps = PrefixMaps(((f"{tmp_path}/My Apps/sky", "app"),))
        settings = AppleBuildSettings.machine(maps, tmp_path / "build", Configuration.DEBUG)

        assert settings[0] == f'OTHER_CFLAGS=$(inherited) "-fdebug-prefix-map={tmp_path.as_posix()}/build=." "-ffile-prefix-map={tmp_path}/My Apps/sky/=app/"'
        assert settings[1] == f'OTHER_SWIFT_FLAGS=$(inherited) "-file-compilation-dir" "." "-prefix-serialized-debugging-options" "-file-prefix-map" "{tmp_path}/My Apps/sky=app"'

    def test_a_release_points_its_debug_information_at_no_module_of_the_machine(self, tmp_path: Path):
        settings = AppleBuildSettings.machine(PrefixMaps(((f"{tmp_path}/sky", "app"),)), tmp_path / "build", Configuration.RELEASE)

        assert settings[1].endswith('"-Xfrontend" "-no-clang-module-breadcrumbs"')
        assert settings[2:] == ["SWIFT_SERIALIZE_DEBUGGING_OPTIONS=NO", "SWIFT_ENABLE_EXPLICIT_MODULES=NO", "CLANG_ENABLE_MODULE_DEBUGGING=NO"]
