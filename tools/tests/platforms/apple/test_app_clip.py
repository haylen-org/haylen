import struct

from haylen.model.merged_contribution import MergedContribution
from haylen.platforms.apple.app_clip import AppClip


class AppClipTest:
    """The size of an App Clip that the App Store accepts and the size that the verification measures for it."""

    @staticmethod
    def variant(invocations: list[str], minimum: str | None = None) -> MergedContribution:
        fields: dict[str, object] = {"content": ["menu"], "invocations": invocations}
        if minimum is not None:
            fields["minimumSystemVersion"] = minimum
        return MergedContribution("appVariant", fields, ("clip",), ("plugin.json",), ())

    def test_only_an_app_clip_of_links_on_ios_17_or_newer_takes_the_larger_limit(self):
        assert AppClip.limit(AppClipTest.variant(["digital"]), "16.3") == AppClip.LIMIT
        assert AppClip.limit(AppClipTest.variant(["digital", "physical"], "17.0"), "16.3") == AppClip.LIMIT
        assert AppClip.limit(AppClipTest.variant(["digital"], "17.0"), "16.3") == AppClip.DIGITAL_LIMIT
        assert AppClip.limit(AppClipTest.variant(["digital"]), "18.0") == AppClip.DIGITAL_LIMIT

    def test_the_size_counts_the_largest_slice_of_each_universal_binary(self, tmp_path):
        slices = [(0x0100000C, 0, 64, 300, 14), (0x01000007, 3, 400, 200, 14)]
        header = struct.pack(">II", AppClip.FAT, len(slices)) + b"".join(struct.pack(">iiIII", *entry) for entry in slices)
        (tmp_path / "AppClip").write_bytes(header.ljust(600, b"\0"))
        (tmp_path / "content.hpak").write_bytes(b"\0" * 50)
        # A file that starts like a universal binary but whose slices lie outside it counts whole.
        (tmp_path / "data.bin").write_bytes(struct.pack(">II", AppClip.FAT, 1) + struct.pack(">iiIII", 7, 3, 8, 4096, 0))
        assert AppClip.size(tmp_path) == 300 + 50 + 28
