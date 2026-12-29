import re
from pathlib import Path

from haylen.model.app_manifest import AppManifest


class AppLanguages:
    """The languages that an app speaks, those of the files in the folder that `localization` of `haylen.json` names, in the form of BCP 47 that the engine reads them in, such as `pt-BR` for `pt_br`. The packages list them, so the settings of a phone offer the person a language for the app alone and the stores show them."""

    DEFAULT = "en"

    @staticmethod
    def of(app: AppManifest) -> tuple[str, ...]:
        """The languages of the app, the one that its texts fall back to first, or none for an app without a folder of languages."""
        folder = app.section("localization").get("folder")
        if folder is None:
            return ()
        found = {AppLanguages.canonical(path.stem) for path in Path(app.folder / "content" / str(folder)).glob("*.json")}
        fallback = AppLanguages.fallback(app)
        return (*(language for language in (fallback,) if language in found), *sorted(found - {fallback}))

    @staticmethod
    def fallback(app: AppManifest) -> str:
        """The language that the app speaks to a person whose language it lacks, or English for an app without one."""
        return AppLanguages.canonical(str(app.section("localization").get("fallback", AppLanguages.DEFAULT)))

    @staticmethod
    def canonical(tag: str) -> str:
        parts = [part for part in re.split(r"[-_]", tag) if part]
        subtags = [parts[0].lower()] if parts else [AppLanguages.DEFAULT]
        for part in parts[1:]:
            if len(part) == 4 and part.isalpha():
                subtags.append(part.capitalize())
            elif len(part) == 2 and part.isalpha():
                subtags.append(part.upper())
            else:
                subtags.append(part.lower())
        return "-".join(subtags)
