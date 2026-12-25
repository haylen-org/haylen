import re
from pathlib import Path
from typing import ClassVar

import pytest

from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.model.target import Target
from haylen.model.target_environment import TargetEnvironment
from haylen.native.product_binary import ProductBinary
from tests.support.native_binaries import NativeBinaries


class ProductBinaryTest:
    """The check of the prebuilt binaries that plugins put into products, before any product exists."""

    ARM64 = 0x0100000C
    X86_64 = 0x01000007
    IOS = 2
    IOS_SIMULATOR = 7
    ENVIRONMENTS: ClassVar[dict[str, TargetEnvironment]] = {"macos": TargetEnvironment.HOST, "linux": TargetEnvironment.HOST, "windows": TargetEnvironment.HOST}

    @staticmethod
    def target(system: str, architecture: str, minimum: str | None) -> Target:
        environment = ProductBinaryTest.ENVIRONMENTS.get(system, TargetEnvironment.DEVICE)
        return Target(name=f"{system}-test", system=system, environment=environment, architectures={architecture: architecture}, toolchain="clang", minimum_system_version=minimum or "1.0")

    @staticmethod
    def check(tmp_path: Path, data: bytes, system: str, architecture: str, minimum: str | None = None, name: str = "libvendor.so") -> None:
        path = tmp_path / name
        path.write_bytes(data)
        ProductBinary.check(path, ProductBinaryTest.target(system, architecture, minimum), '"productLibrary" "vendor"')

    @pytest.mark.parametrize(
        ("data", "system", "architecture", "minimum"),
        [
            (NativeBinaries.loaded(183, 16384), "android", "arm64-v8a", None),
            (NativeBinaries.loaded(40, 4096), "android", "armeabi-v7a", None),
            (NativeBinaries.loaded(62, 4096), "linux", "x86_64", None),
            (NativeBinaries.pe(0xAA64), "windows", "arm64", None),
            (NativeBinaries.macho([ARM64, X86_64], (13, 0, 0)), "macos", "x86_64", "13.0"),
            (NativeBinaries.archive([("vendor.o", b"\0asm\1\0\0\0")]), "web", "wasm32", None),
            (NativeBinaries.archive([("", b"index"), ("vendor.o", NativeBinaries.macho([ARM64], platform=IOS, filetype=1))]), "ios", "arm64", "15.0"),
        ],
    )
    def test_a_binary_of_the_architecture_and_system_of_the_target_passes(self, tmp_path: Path, data: bytes, system: str, architecture: str, minimum: str | None):
        ProductBinaryTest.check(tmp_path, data, system, architecture, minimum)

    @pytest.mark.parametrize(
        ("data", "system", "architecture", "minimum", "message"),
        [
            (NativeBinaries.loaded(183, 4096), "android", "arm64-v8a", None, "aligns its loaded segments to pages smaller than 16 KB"),
            (NativeBinaries.loaded(62, 16384), "android", "arm64-v8a", None, 'runs on another machine than the architecture "arm64-v8a"'),
            (NativeBinaries.loaded(62, 4096, ".llvmbc"), "linux", "x86_64", None, "holds the intermediate code of a compiler"),
            (NativeBinaries.pe(0x8664), "windows", "arm64", None, 'runs on another machine than the architecture "arm64"'),
            (NativeBinaries.macho([X86_64], platform=IOS), "ios", "arm64", "15.0", 'holds no code of the architecture "arm64"'),
            (NativeBinaries.macho([ARM64], (17, 0, 0), platform=IOS), "ios", "arm64", "15.0", "runs on 17.0.0 or newer, and the app runs on 15.0"),
            (NativeBinaries.macho([ARM64], platform=IOS_SIMULATOR), "ios", "arm64", "15.0", 'is built for another Apple platform than the target "ios-test"'),
            (NativeBinaries.macho([ARM64], bitcode=True, platform=IOS), "ios", "arm64", None, "holds the intermediate code of a compiler"),
            (NativeBinaries.archive([("vendor.o", NativeBinaries.macho([X86_64], platform=IOS, filetype=1))]), "ios", "arm64", None, 'holds no code of the architecture "arm64"'),
            (NativeBinaries.archive([("vendor.o", b"BC\xc0\xde")]), "ios", "arm64", None, "holds the intermediate code of a compiler"),
            (NativeBinaries.archive([("vendor.o", NativeBinaries.macho([ARM64], platform=IOS, filetype=1))])[:-1], "ios", "arm64", None, "is a damaged archive"),
            (NativeBinaries.archive([("vendor.o", b"\xce\xfa\xed\xfe" + bytes(24))]), "ios", "arm64", None, "holds an object that is no 64-bit Mach-O file"),
            (b"BC\xc0\xde", "linux", "x86_64", None, "holds the intermediate code of a compiler"),
            (b"Plain text.", "linux", "x86_64", None, "is no binary of a system that Haylen knows"),
            (NativeBinaries.archive([("vendor.o", b"BC\xc0\xde")]), "web", "wasm32", None, "holds the intermediate code of a compiler"),
            (NativeBinaries.archive([("vendor.o", b"\x7fELF")]), "web", "wasm32", None, "holds an object that is no WebAssembly"),
            (NativeBinaries.loaded(62, 4096), "web", "wasm32", None, "is an ELF file, while the web takes static archives of WebAssembly objects"),
        ],
    )
    def test_a_binary_that_cannot_run_in_the_product_is_refused_with_its_reason(self, tmp_path: Path, data: bytes, system: str, architecture: str, minimum: str | None, message: str):
        with pytest.raises(InvalidManifestError, match=re.escape(message)) as refusal:
            ProductBinaryTest.check(tmp_path, data, system, architecture, minimum)
        assert '"productLibrary" "vendor"' in refusal.value.message

    @pytest.mark.parametrize(("system", "folder"), [("ios", "."), ("macos", "Versions/A")])
    def test_a_framework_is_checked_through_its_binary(self, tmp_path: Path, system: str, folder: str):
        framework = tmp_path / "Vendor.framework"
        (framework / folder).mkdir(parents=True)
        (framework / folder / "Vendor").write_bytes(NativeBinaries.macho([ProductBinaryTest.X86_64]))
        with pytest.raises(InvalidManifestError, match=re.escape('holds no code of the architecture "arm64"')):
            ProductBinary.check(framework, ProductBinaryTest.target(system, "arm64", None), '"productLibrary" "Vendor.framework"')

    @pytest.mark.parametrize(("data", "dynamic"), [(NativeBinaries.macho([ARM64, X86_64]), True), (NativeBinaries.archive([("vendor.o", NativeBinaries.macho([ARM64], filetype=1))]), False)])
    def test_a_dynamic_library_is_told_from_a_static_one(self, tmp_path: Path, data: bytes, dynamic: bool):
        path = tmp_path / "libvendor"
        path.write_bytes(data)

        assert ProductBinary.is_dynamic(path) is dynamic
