import re
from pathlib import PurePosixPath

from tests.support.tracked_files import TrackedFiles


class RepositoryFilesTest:
    """The repository holds only what belongs in it: every font sits next to the license file that its license requires, and no private or temporary file and no output of the import cache is tracked."""

    FONT_SUFFIXES = (".otf", ".ttf", ".woff", ".woff2")
    PRIVATE = re.compile(
        r"\.(?:cer|crt|der|jks|key|keystore|log|mobileprovision|p12|p8|pem|pfx|provisionprofile)$"
        r"|(?:^|/)(?:\.env(?:\.[^/]*)?|local\.properties|luac\.out|\.DS_Store|Thumbs\.db)$"
        r"|(?:^|/)(?:build|\.cache|\.gradle|\.tools|\.venv|__pycache__|DerivedData|node_modules|xcuserdata)/"
    )

    def test_every_font_sits_next_to_its_license(self):
        folders = {PurePosixPath(name).parent for name in TrackedFiles.names() if name.lower().endswith(RepositoryFilesTest.FONT_SUFFIXES)}
        licensed = {PurePosixPath(name).parent for name in TrackedFiles.names() if re.search(r"(?:^|-)license\.(?:txt|md)$", PurePosixPath(name).name.lower())}
        assert sorted(str(folder) for folder in folders - licensed) == []

    def test_no_private_or_temporary_file_is_tracked(self):
        assert [name for name in TrackedFiles.names() if RepositoryFilesTest.PRIVATE.search(name)] == []

    def test_no_output_of_the_import_cache_is_tracked(self):
        names = TrackedFiles.names()
        compiled = [name for name in names if name.endswith(".shader")]
        converted = [name for name in names if name.endswith(".ktx2") and name.removesuffix(".ktx2") + ".exr" in names]
        assert compiled + converted == [], "The tooling compiles shaders and converts OpenEXR images into the import cache of each app under `build/`, so the repository keeps only their sources."
