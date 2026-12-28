import shutil
from pathlib import Path

from haylen.core.repository import Repository


class SdkGuide:
    """The short guide for an AI that writes apps, `docs/llms.txt`, which every SDK holds next to its manifest, so it is at hand wherever the SDK goes."""

    SOURCE = Repository.ROOT / "docs" / "llms.txt"

    @staticmethod
    def install(folder: Path) -> None:
        shutil.copyfile(SdkGuide.SOURCE, folder / SdkGuide.SOURCE.name)
