import pytest

from haylen.core.errors.build_error import BuildError
from haylen.native.elf_file import ElfFile
from haylen.platforms.android.android_library_check import AndroidLibraryCheck
from tests.support.native_binaries import NativeBinaries


class AndroidLibraryCheckTest:
    """The check of the system libraries of the library of an app: it passes when the library needs every listed library and, for a library that holds only the engine, nothing else but the libraries of the toolchain, and it names a listed library that the library does not need and a needed library that the list lacks."""

    NEEDED = ("libEGL.so", "libandroid.so", "libmediandk.so", "libdl.so", "liblog.so", "libm.so", "libc.so")
    LISTED = ("android", "log", "EGL", "mediandk")

    @pytest.fixture(params=[True, False], ids=["64-bit", "32-bit"])
    def library(self, request) -> ElfFile:
        return ElfFile(NativeBinaries.elf(["JNI_OnLoad"], libraries=AndroidLibraryCheckTest.NEEDED, wide=request.param), '"libhaylen-app.so"')

    def test_a_library_that_needs_exactly_the_list_and_the_toolchain_passes(self, library):
        assert AndroidLibraryCheck.problems(library, "arm64-v8a", AndroidLibraryCheckTest.LISTED, True) == []

    def test_a_listed_library_that_the_library_does_not_need_fails(self, library):
        [problem] = AndroidLibraryCheck.problems(library, "arm64-v8a", (*AndroidLibraryCheckTest.LISTED, "jnigraphics"), False)
        assert problem.startswith('The engine links "libjnigraphics.so" on Android, while "libhaylen-app.so" of "arm64-v8a" uses none of their symbols.')

    def test_a_needed_library_that_the_list_lacks_fails_only_where_the_library_holds_only_the_engine(self, library):
        [problem] = AndroidLibraryCheck.problems(library, "x86_64", ("android", "log", "EGL"), True)
        assert 'of "x86_64" needs "libmediandk.so", which "HAYLEN_ANDROID_LIBRARIES"' in problem
        assert AndroidLibraryCheck.problems(library, "x86_64", ("android", "log", "EGL"), False) == []

    def test_a_library_that_is_no_elf_file_fails_with_its_origin(self):
        with pytest.raises(BuildError, match="is damaged or no ELF file"):
            ElfFile(b"\x7fELF\x02\x01\x01", '"libhaylen-app.so"').needed_libraries()
