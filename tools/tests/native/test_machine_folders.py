import plistlib
import zipfile
from pathlib import Path
from types import SimpleNamespace

import pytest

from haylen.core.repository import Repository
from haylen.model.product_folders import ProductFolders
from haylen.model.verification_check import VerificationCheck
from haylen.native.machine_folders import MachineFolders
from haylen.platforms.android.android_apk import AndroidApk
from haylen.platforms.android.android_verifier import AndroidVerifier
from haylen.platforms.apple.app_bundle import AppBundle
from haylen.platforms.apple.apple_verifier import AppleVerifier
from haylen.platforms.web.web_verifier import WebVerifier


class MachineFoldersTest:
    """The verification of a Release build reads the code that it ships and its symbols for every folder of the machine that built them, which the maps of the compiles name by fixed names: the executable and the native libraries of Linux, the Mach-O files of an Apple app and its dSYMs, the native libraries of an APK with the debug information of its bundle, and the files of a site with its source map."""

    def product(self, tmp_path: Path, path: Path) -> SimpleNamespace:
        """A built product of an app with a plugin outside the folder of the app, whose symbols lie in the folders of the product."""
        plugin = SimpleNamespace(id="store", folder=tmp_path / "plugins" / "store")
        primary = SimpleNamespace(sdk=SimpleNamespace(manifest=SimpleNamespace(folder=tmp_path / "sdk")), plugins=(plugin,))
        resolved = SimpleNamespace(app=SimpleNamespace(folder=tmp_path / "app"), primary=primary)
        folders = ProductFolders(tmp_path / "build" / "release")
        folders.symbols.mkdir(parents=True, exist_ok=True)
        return SimpleNamespace(path=path, prepared=SimpleNamespace(product=resolved, folders=folders))

    def check(self, tmp_path: Path, content: bytes, environment: dict[str, str] | None = None) -> str:
        """The detail of the check of one shipped file of the product of `product` that holds `content`."""
        library = tmp_path / "libhaylen-app.so"
        library.write_bytes(b"\x7fELF\0" + content + b"\0")
        folders = MachineFolders.of(self.product(tmp_path, library).prepared, environment or {})
        return MachineFolders.verify([MachineFolders.Shipped.of_file(library)], folders, "android").detail

    def test_a_binary_that_names_a_folder_of_the_machine_fails_with_the_file_and_the_folder(self, tmp_path: Path):
        binary = tmp_path / "sky"
        symbols = tmp_path / "sky.debug"
        # The app is opened through a link, while the compiler records the folder that it leads to.
        checkout = tmp_path.resolve() / "checkout"
        checkout.mkdir()
        (tmp_path / "app").symlink_to(checkout, target_is_directory=True)
        binary.write_bytes(b"\x7fELF\x00engine/src/core/Engine.cpp\x00")
        symbols.write_bytes(b"\x00" + str(checkout / "src" / "App.cpp").encode() + b"\x00")
        folders = MachineFolders.of(self.product(tmp_path, binary).prepared, {})

        check = MachineFolders.verify([MachineFolders.Shipped.of_file(binary), MachineFolders.Shipped.of_file(symbols)], folders, "desktop")

        assert check.outcome is VerificationCheck.Outcome.FAILED
        assert check.detail.startswith(f"The file `{Repository.shown(symbols)}` names the folder `{checkout.as_posix()}` of this machine")

    def test_mapped_names_and_folders_of_other_machines_pass(self, tmp_path: Path):
        binary = tmp_path / "sky"
        binary.write_bytes(
            b"engine/src/core/Engine.cpp\x00app/src/App.cpp\x00sdk/include/haylen/core/Engine.hpp\x00deps/lua/lstrlib.c\x00ndk/sysroot/usr/include/stdlib.h\x00/usr/include/c++/14/vector\x00"
        )
        folders = MachineFolders.of(self.product(tmp_path, binary).prepared, {"VARN_PACKAGE_CACHE": str(tmp_path / "packages")})

        check = MachineFolders.verify([MachineFolders.Shipped.of_file(binary)], folders, "desktop")

        assert check.outcome is VerificationCheck.Outcome.PASSED

    def test_every_folder_that_a_build_reads_is_named_with_what_it_belongs_to(self, tmp_path: Path):
        product = self.product(tmp_path, tmp_path / "sky")
        environment = {"CPM_SOURCE_CACHE": str(tmp_path / "cpm"), "VARN_PACKAGE_CACHE": str(tmp_path / "packages")}

        folders = MachineFolders.of(product.prepared, environment, [tmp_path / "android-sdk"])

        owner = MachineFolders.Owner
        assert [(folder.path, folder.owner, folder.plugin) for folder in folders] == [
            (Path.home(), owner.MACHINE, ""),
            (Repository.ROOT, owner.ENGINE, ""),
            (tmp_path / "sdk", owner.ENGINE, ""),
            (tmp_path / "cpm", owner.DEPENDENCY, ""),
            (tmp_path / "packages", owner.DEPENDENCY, ""),
            (tmp_path / "android-sdk", owner.DEPENDENCY, ""),
            (tmp_path / "build" / "release", owner.APP, ""),
            (tmp_path / "app", owner.APP, ""),
            (tmp_path / "plugins" / "store", owner.PLUGIN, "store"),
        ]

    def test_the_message_says_what_to_do_by_what_the_named_folder_belongs_to(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        # The projects of a person lie in the home folder, which every build names too.
        for variable in ("HOME", "USERPROFILE"):
            monkeypatch.setenv(variable, str(tmp_path))
        app = self.check(tmp_path, str(tmp_path / "app" / "apple" / "AppBridge.swift").encode())
        assert app.endswith(
            'A source of the app keeps its own path, such as through "#filePath", which no map of the compiles reaches. Write the name of the file instead of its full path, and build the app again.'
        )
        plugin = self.check(tmp_path, str(tmp_path / "plugins" / "store" / "native" / "Store.cpp").encode())
        assert plugin.endswith(
            'A source of the plugin "store" keeps its own path, such as through "#filePath", which no map of the compiles reaches. Make the plugin write the name of the file instead of its full path, and build the app again.'
        )
        sdk = self.check(tmp_path, str(tmp_path / "sdk" / "include" / "haylen" / "core" / "Engine.hpp").encode())
        assert sdk.endswith(
            'The folder holds the engine SDK or the engine that it was built from, so the SDK was built without the maps of the folders of the machine. Build the engine SDK again with "haylen sdk build", and then the app.'
        )
        dependency = self.check(tmp_path, str(tmp_path / "cpm" / "lua" / "lstrlib.c").encode(), {"CPM_SOURCE_CACHE": str(tmp_path / "cpm")})
        assert dependency.endswith(
            "The folder holds the sources or the toolchain of a library that the engine builds into its SDK, which keeps the path. Update the engine to a version that builds that library without the folders of the machine, build its SDK again and then the app."
        )
        home = self.check(tmp_path, b"compiler: " + (Path.home() / ".tools" / "sccache").as_posix().encode() + b" clang -O3")
        assert f"names the folder `{Path.home().as_posix()}` of this machine" in home
        assert home.endswith(
            'Nothing tells which compile kept it, such as a tool of the build that a library inside the engine SDK records. Build the engine SDK again with "haylen sdk build" and then the app, and update the engine when the path stays.'
        )

    def test_an_apk_names_the_native_library_or_the_bundled_debug_information_that_names_a_folder(self, tmp_path: Path):
        product = self.product(tmp_path, tmp_path / "app.apk")
        with zipfile.ZipFile(product.path, "w") as apk:
            apk.writestr("lib/x86_64/libhaylen-app.so", b"\x7fELFengine/src/core/Engine.cpp\0")
            apk.writestr("assets/app/manifest.json", str(tmp_path / "app").encode())
            apk.writestr("lib/x86_64/libnative-test.so", b"\x7fELFndk/toolchains/llvm/prebuilt/sysroot/usr/include/stdlib.h\0")
        bundle = tmp_path / "app.aab"
        entry = f"{AndroidVerifier.BUNDLE_SYMBOLS}/x86_64/libstore.so.dbg"
        with zipfile.ZipFile(bundle, "w") as archive:
            archive.writestr(entry, b"\0" + str(tmp_path / "plugins" / "store" / "native" / "Store.cpp").encode())
        android = tmp_path / "android-sdk"
        android.mkdir()
        verifier = AndroidVerifier(SimpleNamespace(environment={"ANDROID_HOME": str(android)}))
        apk = AndroidApk(product.path)

        clean = verifier.machine_folders(product, apk, apk.entries(), tmp_path / "missing.aab")
        assert clean.outcome is VerificationCheck.Outcome.PASSED
        leaking = verifier.machine_folders(product, apk, apk.entries(), bundle)
        assert leaking.outcome is VerificationCheck.Outcome.FAILED
        assert leaking.detail.startswith(f'The file "{entry}" of `{Repository.shown(bundle)}` names the folder `{(tmp_path / "plugins" / "store").as_posix()}`')

    def test_a_site_fails_on_its_runtime_and_reads_no_shard_of_its_release(self, tmp_path: Path):
        site = tmp_path / "site"
        (site / "app").mkdir(parents=True)
        (site / "haylen.js").write_text("var scriptDirectory = '';\n", encoding="utf-8")
        (site / "app" / "content-0.hpak").write_bytes(str(tmp_path / "app").encode())
        product = self.product(tmp_path, site)
        (product.prepared.folders.symbols / "haylen.wasm.map").write_text('{"sources": ["engine/src/core/Engine.cpp"]}', encoding="utf-8")

        assert WebVerifier.machine_folders(product, {}).outcome is VerificationCheck.Outcome.PASSED
        (site / "haylen.js").write_text(f"var scriptDirectory = '{tmp_path / 'app'}';\n", encoding="utf-8")
        check = WebVerifier.machine_folders(product, {})
        assert check.outcome is VerificationCheck.Outcome.FAILED
        assert check.detail.startswith(f"The file `{Repository.shown(site / 'haylen.js')}` names the folder `{(tmp_path / 'app').as_posix()}`")

    def test_an_apple_app_ships_its_executables_and_native_libraries_as_its_code(self, tmp_path: Path):
        bundle = tmp_path / "Sky.app"
        (bundle / "Frameworks" / "store.framework").mkdir(parents=True)
        (bundle / "app").mkdir()
        (bundle / "Sky").write_bytes(bytes.fromhex("cffaedfe") + b"code")
        (bundle / "Frameworks" / "store.framework" / "store").write_bytes(bytes.fromhex("cafebabe") + b"code")
        (bundle / "Info.plist").write_bytes(plistlib.dumps({"CFBundleExecutable": "Sky"}))
        (bundle / "app" / "content-0.hpak").write_bytes(b"HPAK")

        found = AppBundle(SimpleNamespace(), bundle, mac=False).binaries()
        assert found == [bundle / "Frameworks" / "store.framework" / "store", bundle / "Sky"]

    def test_a_native_library_that_names_the_ndk_of_the_android_sdk_fails(self, tmp_path: Path):
        android = tmp_path / "android-sdk"
        header = android / "ndk" / "30.0.16248370" / "toolchains" / "llvm" / "prebuilt" / "darwin-x86_64" / "sysroot" / "usr" / "include" / "stdlib.h"
        header.parent.mkdir(parents=True)
        product = self.product(tmp_path, tmp_path / "app.apk")
        with zipfile.ZipFile(product.path, "w") as apk:
            apk.writestr("lib/x86_64/libnative-test.so", b"\x7fELF" + str(header).encode() + b"\0")
        apk = AndroidApk(product.path)

        check = AndroidVerifier(SimpleNamespace(environment={"ANDROID_HOME": str(android)})).machine_folders(product, apk, apk.entries(), tmp_path / "missing.aab")

        assert check.outcome is VerificationCheck.Outcome.FAILED
        assert check.detail.startswith(f'The file "lib/x86_64/libnative-test.so" of `{Repository.shown(product.path)}` names the folder `{android.as_posix()}` of this machine')

    def test_an_apple_app_reads_its_dsyms_but_their_relocation_maps_and_the_bridging_header_of_the_swift_module(self, tmp_path: Path):
        bundle = tmp_path / "Sky.app"
        bundle.mkdir()
        (bundle / "Info.plist").write_bytes(plistlib.dumps({"CFBundleExecutable": "Sky"}))
        (bundle / "Sky").write_bytes(bytes.fromhex("cffaedfe") + b"app/src/App.cpp\0")
        product = self.product(tmp_path, bundle)
        dsym = product.prepared.folders.symbols / "Sky.app.dSYM" / "Contents" / "Resources"
        (dsym / "DWARF").mkdir(parents=True)
        (dsym / "Relocations" / "aarch64").mkdir(parents=True)
        # The Swift module of the app keeps the path of the bridging header and its preprocessed contents, which name the headers of the engine in the derived data.
        header = (product.prepared.folders.project / "HaylenBridging.h").as_posix().encode()
        included = (product.prepared.folders.build / "derived" / "Build" / "Products" / "Release" / "include" / "haylen" / "platform" / "apple" / "HaylenPlugin.h").as_posix().encode()
        module = b"\0" + header + b"\0\0\0" + b'# 1 "' + header + b'"\n# 1 "' + included + b'" 1\n@protocol HaylenPlugin;\n\0'
        (dsym / "DWARF" / "Sky").write_bytes(b"\0build/build/derived/Build/Products/Release/HaylenApp.swiftmodule\0" + module)
        (dsym / "Relocations" / "aarch64" / "Sky.yml").write_text(f"binary-path: '{tmp_path / 'app'}/derived/Sky.app/Sky'\n", encoding="utf-8")
        verifier = AppleVerifier(SimpleNamespace(environment={}))
        app = AppBundle(SimpleNamespace(), bundle, mac=False)

        assert verifier.machine_folders(product, app).outcome is VerificationCheck.Outcome.PASSED
        (dsym / "DWARF" / "Sky").write_bytes(module + str(tmp_path / "app" / "apple" / "AppBridge.swift").encode() + b"\0")
        check = verifier.machine_folders(product, app)
        assert check.outcome is VerificationCheck.Outcome.FAILED
        assert check.detail.startswith(f"The file `{Repository.shown(dsym / 'DWARF' / 'Sky')}` names the folder `{(tmp_path / 'app').as_posix()}`")
