import json
from pathlib import Path

from haylen.model.sdk_license import SdkLicense


class SdkLicenses:
    """The licenses that the SDKs of the tests carry: one of the engine, one of each library that only some programs link and one of an optional plugin."""

    ENTRIES = (
        SdkLicense(name="Haylen", license="MIT", file="haylen.txt", libraries=("haylen",), plugins=()),
        SdkLicense(name="Window Library", license="Zlib", file="window-library.txt", libraries=("haylen-runtime",), plugins=()),
        SdkLicense(name="Lua", license="MIT", file="lua.txt", libraries=("haylen-lua", "haylen-content"), plugins=()),
        SdkLicense(name="Server Library", license="BSD-3-Clause", file="server-library.txt", libraries=("haylen-server",), plugins=()),
        SdkLicense(name="Box2D", license="MIT", file="box2d.txt", libraries=(), plugins=("haylen.physics2d.box2d",)),
    )

    @staticmethod
    def write(root: Path, folder: str = "licenses") -> list[dict]:
        """Writes the texts into a folder of an SDK and returns the licenses as the slice of a manifest lists them."""
        (root / folder).mkdir(parents=True, exist_ok=True)
        for entry in SdkLicenses.ENTRIES:
            (root / folder / entry.file).write_text(f"The license of {entry.name}.\n", encoding="utf-8")
        return [{**entry.describe(), "file": f"{folder}/{entry.file}"} for entry in SdkLicenses.ENTRIES]

    @staticmethod
    def install(prefix: Path) -> None:
        """Writes the texts with their index, as the install of the engine does."""
        SdkLicenses.write(prefix, SdkLicense.FOLDER.as_posix())
        (prefix / SdkLicense.FOLDER / SdkLicense.INDEX).write_text(json.dumps([entry.describe() for entry in SdkLicenses.ENTRIES]), encoding="utf-8")
