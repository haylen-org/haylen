from pathlib import Path

from haylen.model.verification_check import VerificationCheck
from haylen.native.c_library_check import CLibraryCheck
from tests.support.native_binaries import NativeBinaries


class CLibraryCheckTest:
    """A Linux app starts on the oldest glibc that it names only when none of its files needs a newer one, which the versions of their symbols tell."""

    def test_a_file_that_needs_a_newer_c_library_is_named_with_the_symbols_that_need_it(self, tmp_path: Path):
        (tmp_path / "island").write_bytes(NativeBinaries.versioned("libc.so.6", {"malloc": "GLIBC_2.2.5", "memfd_create": "GLIBC_2.27"}))
        (tmp_path / "haylen.json").write_text("{}", encoding="utf-8")
        assert CLibraryCheck.verify(tmp_path, "2.28", "desktop").outcome is VerificationCheck.Outcome.PASSED

        (tmp_path / "lib").mkdir()
        (tmp_path / "lib" / "libmaps.so").write_bytes(NativeBinaries.versioned("libm.so.6", {"fmod": "GLIBC_2.38", "hypot": "GLIBC_2.35", "free": "GLIBC_PRIVATE", "fmodf": "GLIBC_2.38"}))
        check = CLibraryCheck.verify(tmp_path, "2.28", "desktop")
        assert check.outcome is VerificationCheck.Outcome.FAILED
        assert 'libmaps.so` needs glibc 2.38 for "fmod", "fmodf". Ship a build' in check.detail
        assert '"platforms.linux.minimumSystemVersion" of "haylen.json" to "2.38"' in check.detail
        assert CLibraryCheck.verify(tmp_path, "2.38", "desktop").outcome is VerificationCheck.Outcome.PASSED
