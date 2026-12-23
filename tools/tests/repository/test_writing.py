import base64

from haylen.core.repository import Repository
from tests.support.tracked_files import TrackedFiles


class WritingTest:
    """No file names another engine or the authors and tools of third-party art."""

    def test_no_file_names_another_engine_or_the_authors_and_tools_of_third_party_art(self):
        # The bytes of binary files hold the metadata that tools write. The names are kept encoded, so this test names none of them itself.
        words = base64.b64decode(
            "a2VubmV5CnJ1YmJlcmR1Y2sKcmFuZG9tbWluZApvcGVuZ2FtZWFydAphc2Vwcml0ZQp0ZXh0dXJlcGFja2VyCnBpeGVsbWF0b3IKZ2FtZXN5bnRoCnNvdW5kYm9vdGgKZmwgc3R1ZGlvCmxvZ2ljIGV4cHJlc3MKYWRtb2IKZmlyZWJhc2UKYnVubnltYXJrCmdvZG90CnVucmVhbCBlbmdpbmUKY29jb3MyZApkZWZvbGQKZ2FtZW1ha2VyCnBoYXNlcgpwaXhpanMKZ29vZ2xlIHNpZ24KZ29vZ2xlIGlkZW50aXR5CmVwaWMgb25saW5l"
        ).split(b"\n")
        found = []
        for name in TrackedFiles.names():
            lowered = (Repository.ROOT / name).read_bytes().lower()
            if any(word in lowered for word in words):
                found.append(name)
        assert found == []
