import re

import pytest

from haylen.core.errors.build_error import BuildError
from haylen.platforms.android.android_library_check import AndroidLibraryCheck
from tests.support.native_binaries import NativeBinaries


class AndroidLibraryCheckTest:
    """The check of the system libraries of an ABI: the player library passes when it needs every listed library and nothing else but the libraries of the toolchain, and the check fails with a listed library that it does not need and with a needed library that the list lacks."""

    NEEDED = ("libEGL.so", "libandroid.so", "libmediandk.so", "libdl.so", "liblog.so", "libm.so", "libc.so")

    @pytest.fixture(params=[True, False], ids=["64-bit", "32-bit"])
    def library(self, request, tmp_path):
        library = tmp_path / "libhaylen.so"
        library.write_bytes(NativeBinaries.elf(["JNI_OnLoad"], libraries=AndroidLibraryCheckTest.NEEDED, wide=request.param))
        return library

    def test_a_library_that_needs_exactly_the_list_and_the_toolchain_passes(self, library):
        AndroidLibraryCheck.check(library, "arm64-v8a", ("android", "log", "EGL", "mediandk"))

    def test_a_listed_library_that_the_player_does_not_need_fails(self, library):
        with pytest.raises(BuildError, match=re.escape('The engine links "libjnigraphics.so" on Android, while')):
            AndroidLibraryCheck.check(library, "arm64-v8a", ("android", "log", "EGL", "jnigraphics", "mediandk"))

    def test_a_needed_library_that_the_list_lacks_fails(self, library):
        with pytest.raises(BuildError, match=re.escape('of "x86_64" needs "libmediandk.so", which "HAYLEN_ANDROID_LIBRARIES"')):
            AndroidLibraryCheck.check(library, "x86_64", ("android", "log", "EGL"))

    def test_a_library_that_is_no_elf_file_fails_with_its_path(self, tmp_path):
        library = tmp_path / "libhaylen.so"
        library.write_bytes(b"\x7fELF\x02\x01\x01")
        with pytest.raises(BuildError, match="is damaged or no ELF file"):
            AndroidLibraryCheck.check(library, "x86_64", ("android",))
