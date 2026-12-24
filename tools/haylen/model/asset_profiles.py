from collections.abc import Mapping
from pathlib import PurePosixPath

from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.file_suffix import FileSuffix


class AssetProfiles:
    """The profiles of the `textures` and `models` sections of `haylen.json`, whose rules and model profiles name the profiles that the sections define, and the profile that an asset takes from the rules."""

    SECTIONS = ("textures", "models")
    # The formats of a texture on a platform that its profile does not name: the format that every GPU reads after it transcodes, and the plain pixels for an image that no format of blocks holds.
    DEFAULT_FORMATS = ("uastc", "none")

    @staticmethod
    def check(document: Mapping[str, object], origin: str) -> None:
        """Fails for a rule that names a profile that its section does not define, and for a model profile whose `textures` names a profile that `textures` does not define, with the key as the developer writes it."""
        for section in AssetProfiles.SECTIONS:
            values = document.get(section, {})
            profiles = values.get("profiles", {})
            for index, rule in enumerate(values.get("rules", ()), start=1):
                named = rule.get("profile")
                if named is not None and named not in profiles:
                    raise InvalidManifestError(
                        f'Item {index} of "{section}.rules" in `{origin}` names the profile "{named}", which "{section}.profiles" does not define. Define it there, or name one of its profiles.',
                        origin=origin,
                    )

        textures = document.get("textures", {}).get("profiles", {})
        for name, profile in document.get("models", {}).get("profiles", {}).items():
            texture = profile.get("textures")
            if texture is not None and texture not in textures:
                raise InvalidManifestError(
                    f'The key "models.profiles.{name}.textures" of `{origin}` names the profile "{texture}", which "textures.profiles" does not define. Define it there.',
                    origin=origin,
                )

    @staticmethod
    def of_asset(section: Mapping[str, object], asset: str, unmatched: Mapping[str, object] | None = None) -> Mapping[str, object] | None:
        """The profile that an asset takes in a section, from the first rule whose pattern matches its path, or none for an asset whose rule names no profile, which reaches the package as it is, and `unmatched` for an asset that no rule matches."""
        path = PurePosixPath(FileSuffix.lowered(asset))
        for rule in section.get("rules", ()):
            if path.full_match(FileSuffix.lowered(str(rule["match"]))):
                return section["profiles"][rule["profile"]] if "profile" in rule else None
        return unmatched

    @staticmethod
    def formats(profile: Mapping[str, object], platform: str | None) -> tuple[str, ...]:
        """The formats that a texture profile lists for a platform, in the order the build tries them, or the default ones for a platform that it does not name and for a package without a target."""
        named = profile.get("formats", {})
        return tuple(named.get(platform, AssetProfiles.DEFAULT_FORMATS))

    @staticmethod
    def differing_formats(section: Mapping[str, object], platforms: tuple[str, ...]) -> tuple[str, ...]:
        """The names of the texture profiles that give the platforms different formats, whose textures therefore differ between the packages of those platforms."""
        profiles = section.get("profiles", {})
        return tuple(name for name, profile in profiles.items() if len({AssetProfiles.formats(profile, platform) for platform in platforms}) > 1)
