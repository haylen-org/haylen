import json
from collections.abc import Iterable, Mapping
from pathlib import Path

from haylen.model.app_manifest import AppManifest
from haylen.model.asset_pattern import AssetPattern
from haylen.model.asset_profiles import AssetProfiles
from haylen.model.package_layout import PackageLayout


class EmptyRules:
    """The rules of `haylen.json` that fit no file of an app, such as one with a typo in its pattern, which change nothing, so a build names them. The rules of `textures` and `models` read the files that the developer saved, and those of `content.delivery` the files of the package, so a model that Blender converts goes by the name of its source for the first ones and by the name of its GLB file for the last ones."""

    DELIVERY = "content.delivery"

    @staticmethod
    def notes(app: AppManifest, layout: PackageLayout) -> list[str]:
        """A sentence for each rule that fits no file of a package whose assets are up to date. A file counts for every rule that it fits, also when an earlier rule takes it."""
        converted = {output: path for path, entry in layout.conversions().items() for output in entry["outputs"]}
        saved = EmptyRules.assets(converted.get(path, path) for path in layout.unprepared())
        left_out = EmptyRules.left_out(app, layout)
        notes = []
        for section in AssetProfiles.SECTIONS:
            for place, rule in enumerate(app.section(section).get("rules", ()), start=1):
                if not EmptyRules.fits(rule["match"], saved, left_out):
                    notes.append(EmptyRules.pattern_note(app, f"{section}.rules", place, rule["match"]))

        files = layout.files()
        carried = EmptyRules.assets(files)
        content = app.section("content")
        for place, rule in enumerate(content.get("delivery", ()), start=1):
            if "match" in rule:
                if not EmptyRules.fits(rule["match"], carried, left_out):
                    notes.append(EmptyRules.pattern_note(app, EmptyRules.DELIVERY, place, rule["match"]))
                continue
            patterns = EmptyRules.group_patterns(files, content.get("groups"), rule.get("group"))
            if patterns is not None and not any(EmptyRules.fits(pattern, carried, left_out) for pattern in patterns):
                notes.append(
                    f'Item {place} of "{EmptyRules.DELIVERY}" in `{app.origin}` names the group "{rule["group"]}", which holds no file of the app, so it changes nothing. Check the paths of the group in `{content["groups"]}`.'
                )
        return notes

    @staticmethod
    def pattern_note(app: AppManifest, key: str, place: int, pattern: str) -> str:
        return f'Item {place} of "{key}" in `{app.origin}` matches no file of the app, so it changes nothing. Check its pattern "{pattern}".'

    @staticmethod
    def assets(paths: Iterable[str]) -> list[str]:
        """The asset paths of the files of the content among package paths."""
        return [asset for asset in map(PackageLayout.asset_path, paths) if asset is not None]

    @staticmethod
    def left_out(app: AppManifest, layout: PackageLayout) -> tuple[str, ...]:
        """The prefixes of the assets of the plugins that the app lists, in a build profile too, and that this package leaves out, whose files are in other builds."""
        document = AppManifest.load(app.folder, None, app.values.environment, complete=False).document
        listed = set(document.get("plugins", {})).union(*(profile.get("plugins", {}) for profile in document.get("profiles", {}).values()))
        return tuple(f"@{identifier}/" for identifier in listed.difference(layout.plugins))

    @staticmethod
    def fits(pattern: str, assets: Iterable[str], left_out: tuple[str, ...]) -> bool:
        """Whether a pattern fits an asset, or names those of a plugin that this package leaves out."""
        return pattern.startswith(left_out) or any(AssetPattern.matches(pattern, asset) for asset in assets)

    @staticmethod
    def group_patterns(files: Mapping[str, Path], manifest: str | None, group: str | None) -> list[str] | None:
        """The patterns of the entries of a preload group: the path of a file, or every file under a folder, whose path ends with a slash. It is none for a group that the group manifest does not define as the engine reads it, which the engine refuses with a sentence of its own as the app starts."""
        file = files.get(PackageLayout.package_path(manifest)) if manifest else None
        if file is None:
            return None
        try:
            groups = json.loads(file.read_text(encoding="utf-8"))["groups"]
            paths = [entry if isinstance(entry, str) else entry["path"] for entry in groups[group]]
        except ValueError, KeyError, TypeError:
            return None
        return [f"{path}**" if path.endswith("/") else path for path in paths]
