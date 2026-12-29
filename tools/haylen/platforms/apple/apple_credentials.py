from collections.abc import Mapping
from dataclasses import dataclass
from pathlib import Path

from haylen.core.errors.invalid_option_error import InvalidOptionError


@dataclass(frozen=True)
class AppleCredentials:
    """What signs and notarizes the packages of Apple platforms, which the environment names and no command prints: the name of the Developer ID identity in the keychain, which signs what people install from outside the store, and the key of the App Store Connect API, with which the notary and the signing in the cloud know the team."""

    IDENTITY = "HAYLEN_APPLE_DEVELOPER_ID"
    KEY = "HAYLEN_APPLE_API_KEY"
    KEY_ID = "HAYLEN_APPLE_API_KEY_ID"
    ISSUER = "HAYLEN_APPLE_API_ISSUER"

    identity: str | None
    key: tuple[Path, str, str] | None

    @staticmethod
    def of(environment: Mapping[str, str]) -> AppleCredentials:
        """The credentials of the environment, which fails when it names a part of the key without the others."""
        named = {name: environment.get(name) for name in (AppleCredentials.KEY, AppleCredentials.KEY_ID, AppleCredentials.ISSUER)}
        lacking = [name for name, value in named.items() if not value]
        identity = environment.get(AppleCredentials.IDENTITY) or None
        if len(lacking) == len(named):
            return AppleCredentials(identity, None)
        if lacking:
            missing = " and ".join(f'"{name}"' for name in lacking)
            raise InvalidOptionError(
                f"The environment names a part of the key of the App Store Connect API and lacks {missing}. The key is the file of the private key, its key ID and the issuer ID of the team."
            )
        path = Path(str(named[AppleCredentials.KEY])).expanduser()
        if not path.is_file():
            raise InvalidOptionError(f'The variable "{AppleCredentials.KEY}" names a file that does not exist. Give it the path of the private key, "AuthKey_<key ID>.p8".')
        return AppleCredentials(identity, (path, str(named[AppleCredentials.KEY_ID]), str(named[AppleCredentials.ISSUER])))

    def notary(self) -> list[object]:
        """The options that tell the notary the team."""
        assert self.key is not None
        path, key_id, issuer = self.key
        return ["--key", path, "--key-id", key_id, "--issuer", issuer]

    def xcode(self) -> list[object]:
        """The options that let Xcode sign in the cloud, or none for a Mac whose Xcode knows the account of the team."""
        if self.key is None:
            return []
        path, key_id, issuer = self.key
        return ["-authenticationKeyPath", path, "-authenticationKeyID", key_id, "-authenticationKeyIssuerID", issuer]
