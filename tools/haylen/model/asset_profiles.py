from collections.abc import Mapping

from haylen.core.errors.invalid_manifest_error import InvalidManifestError


class AssetProfiles:
    """The profiles of the `textures` and `models` sections of `haylen.json`, whose rules and model profiles name the profiles that the sections define."""

    SECTIONS = ("textures", "models")

    @staticmethod
    def check(document: Mapping[str, object], origin: str) -> None:
        """Fails for a rule that names a profile that its section does not define, and for a model profile whose `textures` names a profile that `textures` does not define, with the key as the developer writes it."""
        for section in AssetProfiles.SECTIONS:
            values = document.get(section, {})
            profiles = values.get("profiles", {})
            for index, rule in enumerate(values.get("rules", ()), start=1):
                if rule["profile"] not in profiles:
                    raise InvalidManifestError(
                        f'Item {index} of "{section}.rules" in `{origin}` names the profile "{rule["profile"]}", which "{section}.profiles" does not define. Define it there, or name one of its profiles.',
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
