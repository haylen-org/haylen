from pathlib import Path

import pytest

from haylen.core.errors.damaged_file_error import DamagedFileError
from haylen.native.pe_file import PeFile
from tests.support.pe_binaries import PeBinaries


class PeFileTest:
    """An executable or a DLL of Windows tells the names that it exports, the DLLs that it needs and its resources through the section that holds each address."""

    @pytest.mark.parametrize("wide", [True, False])
    def test_reads_the_exports_the_needed_dlls_and_the_resources(self, wide: bool):
        data = PeBinaries.build(["haylen_plugin_maps", "helper"], ["KERNEL32.dll", "VCRUNTIME140.dll"], {PeFile.VERSION: b"version", PeFile.MANIFEST: b"manifest"}, wide)
        file = PeFile(data, Path("maps.dll"))

        assert file.is_wide is wide
        assert file.exports() == ["haylen_plugin_maps", "helper"]
        assert file.imports() == ["KERNEL32.dll", "VCRUNTIME140.dll"]
        assert file.resources(PeFile.MANIFEST) == [b"manifest"]
        assert file.resources(PeFile.VERSION) == [b"version"]

    def test_a_file_without_the_tables_has_none_of_them(self):
        file = PeFile(PeBinaries.build(), Path("maps.dll"))

        assert (file.exports(), file.imports(), file.resources(PeFile.MANIFEST)) == ([], [], [])

    @pytest.mark.parametrize("data", [b"", b"not an executable", b"MZ" + bytes(0x80), PeBinaries.build(["helper"])[:0x120]])
    def test_a_file_that_is_no_pe_file_or_ends_early_is_refused(self, data: bytes):
        with pytest.raises(DamagedFileError, match="is no executable or DLL of Windows, or it is damaged"):
            PeFile(data, Path("maps.dll")).exports()
