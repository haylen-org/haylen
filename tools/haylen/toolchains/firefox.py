import shutil
from collections.abc import Mapping
from pathlib import Path

from haylen.core.errors.missing_toolchain_error import MissingToolchainError


class Firefox:
    """The Firefox of this machine, or the one that `HAYLEN_FIREFOX` names, which the checks of the web open pages in without a window through WebDriver BiDi."""

    VARIABLE = "HAYLEN_FIREFOX"
    CANDIDATES = ("/Applications/Firefox.app/Contents/MacOS/firefox", "firefox", r"C:\Program Files\Mozilla Firefox\firefox.exe")

    @staticmethod
    def find(environment: Mapping[str, str]) -> Path | None:
        named = environment.get(Firefox.VARIABLE)
        for candidate in [named] if named else Firefox.CANDIDATES:
            found = shutil.which(candidate)
            if found:
                return Path(found)
            if Path(candidate).is_file():
                return Path(candidate)
        return None

    @staticmethod
    def require(environment: Mapping[str, str]) -> Path:
        found = Firefox.find(environment)
        if found is None:
            raise MissingToolchainError(f'No Firefox was found for the checks of the web in Firefox. Install it, or name it with "{Firefox.VARIABLE}".')
        return found
