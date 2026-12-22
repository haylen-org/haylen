import struct
from collections.abc import Mapping, Sequence
from pathlib import Path
from typing import ClassVar

from haylen.core.errors.invalid_contribution_error import InvalidContributionError
from haylen.core.frozen import Frozen
from haylen.core.version import Version
from haylen.model.merged_contribution import MergedContribution
from haylen.model.package_layout import PackageLayout
from haylen.platforms.apple.property_lists import PropertyLists


class AppClip:
    """The App Clip that the `appVariant` contribution of a plugin brings to an iPhone and iPad app: a second app that the system installs on demand from a link, an App Clip Code, an NFC tag or a QR code, and that runs the engine with the code of the app and the part of its content that the contribution keeps. Its XcodeGen target builds the sources of the app into `AppClip.app` with the bundle identifier of the app followed by `.Clip`, the Info.plist of the app with the keys of `NSAppClip`, the app groups of `storage.appGroups` and its parent app among its entitlements, and its own package, or in Release its own protected release, which the bootstrap of the app opens, since the keys of the app sign it. The app names the App Clip among its entitlements and embeds it in its folder `AppClips`."""

    TARGET = "AppClip"
    # The name of the variant, which the release of the App Clip and the folder of its files in the project take.
    VARIANT = "clip"
    SUFFIX = "Clip"
    # The folder of the iPhone app that holds the App Clip, which xcodebuild fills from the phase "Embed App Clips".
    FOLDER = "AppClips"
    INFO_PLIST = f"{VARIANT}/Info.plist"
    ENTITLEMENTS = f"{VARIANT}/{TARGET}.entitlements"
    PACKAGE = f"{VARIANT}/app"
    PARENT = "com.apple.developer.parent-application-identifiers"
    ASSOCIATED = "com.apple.developer.associated-appclip-app-identifiers"
    KEY = "NSAppClip"
    # The keys of `NSAppClip` that the App Clip takes unless a plugin gives them, which ask for no notification and no confirmation of the location of the person.
    DEFAULTS: ClassVar[dict[str, bool]] = {"NSAppClipRequestEphemeralUserNotification": False, "NSAppClipRequestLocationConfirmation": False}
    # The App Store accepts an App Clip of at most 15 MB uncompressed, or 100 MB when it runs on iOS 17 or newer and people open it through links alone, in the millions of bytes of its sizes.
    LIMIT = 15_000_000
    DIGITAL_LIMIT = 100_000_000
    DIGITAL_SYSTEM = Version.parse("17.0")
    # The magic numbers of a universal Mach-O file, which holds a slice for each architecture, with 32-bit and 64-bit offsets.
    FAT = 0xCAFEBABE
    FAT_64 = 0xCAFEBABF

    def __init__(self, contribution: MergedContribution, minimum: str) -> None:
        self.contribution = contribution
        self.owner = f'the plugin "{contribution.owners[0]}"'
        self.content = tuple(str(path) for path in contribution.fields["content"])
        self.minimum = AppClip.oldest_system(contribution, minimum)

    @staticmethod
    def bundle_identifier(identifier: str) -> str:
        return f"{identifier}.{AppClip.SUFFIX}"

    @staticmethod
    def oldest_system(contribution: MergedContribution, minimum: str) -> str:
        """The oldest iOS that the App Clip runs on: the one that the contribution names, which is never older than the one of the app, or else the one of the app."""
        given = contribution.field("minimumSystemVersion")
        if given is None:
            return minimum
        if Version.parse(str(given)) < Version.parse(minimum):
            raise InvalidContributionError(
                f'The App Clip of the plugin "{contribution.owners[0]}" runs on iOS {given}, older than the iOS {minimum} of the app. Name iOS {minimum} or newer in its "minimumSystemVersion".',
                origin=contribution.origins[0],
            )
        return str(given)

    @staticmethod
    def limit(contribution: MergedContribution, minimum: str) -> int:
        """The largest uncompressed App Clip in bytes that the App Store accepts for the contribution."""
        digital = list(contribution.fields["invocations"]) == ["digital"]
        if digital and Version.parse(AppClip.oldest_system(contribution, minimum)) >= AppClip.DIGITAL_SYSTEM:
            return AppClip.DIGITAL_LIMIT
        return AppClip.LIMIT

    def check_content(self, package: PackageLayout) -> None:
        """Fails for an asset path of the contribution that names no file of the content of the app."""
        assets = [PackageLayout.asset_path(relative) for relative in package.files()]
        held = {asset for asset in assets if asset is not None}
        for path in self.content:
            if not any(asset == path or asset.startswith(f"{path}/") for asset in held):
                raise InvalidContributionError(
                    f'The App Clip of {self.owner} keeps "{path}", which names no file or folder of the content of the app. Give it an asset path relative to "content", or under "@<id>/" for the content of a plugin.',
                    origin=self.contribution.origins[0],
                )

    def info_plist(self, app: Mapping[str, object]) -> dict:
        """The Info.plist of the App Clip: the one of the app with the keys of the contribution, and the keys of `NSAppClip` that neither gives."""
        given = (self.owner, self.contribution.fields.get("infoPlist", {}))
        joined = PropertyLists.join([("the Info.plist of the app", app), given], f'the Info.plist of "{AppClip.TARGET}"')
        keys = joined.setdefault(AppClip.KEY, {})
        for key, value in AppClip.DEFAULTS.items():
            keys.setdefault(key, value)
        return joined

    def entitlements(self, groups: Sequence[tuple[str, Mapping[str, object]]]) -> dict:
        """The entitlements of the App Clip: the app groups of the app, its parent app and the entitlements of the contribution."""
        parent = ("the App Clip", {AppClip.PARENT: ["$(AppIdentifierPrefix)$(HAYLEN_BUNDLE_IDENTIFIER)"]})
        given = (self.owner, self.contribution.fields.get("entitlements", {}))
        return PropertyLists.join([*groups, parent, given], f'the entitlements of "{AppClip.TARGET}"')

    def app_entitlements(self) -> tuple[str, Mapping[str, object]]:
        """The layer of the entitlements of the app that names its App Clip."""
        return (f"the App Clip of {self.owner}", {AppClip.ASSOCIATED: [f"$(AppIdentifierPrefix)$(HAYLEN_BUNDLE_IDENTIFIER).{AppClip.SUFFIX}"]})

    def settings(self, app: Mapping[str, object], info_plist: str, entitlements: str) -> dict[str, object]:
        """The build settings of the App Clip: those of the app with the identity, the Info.plist, the entitlements and the oldest iOS of the App Clip."""
        return {
            **Frozen.thaw(app),
            "PRODUCT_NAME": AppClip.TARGET,
            "PRODUCT_BUNDLE_IDENTIFIER": f"$(HAYLEN_BUNDLE_IDENTIFIER).{AppClip.SUFFIX}",
            "INFOPLIST_FILE": info_plist,
            "CODE_SIGN_ENTITLEMENTS": entitlements,
            "IPHONEOS_DEPLOYMENT_TARGET": self.minimum,
        }

    @staticmethod
    def size(folder: Path) -> int:
        """The size of a built App Clip in bytes, with the largest slice of each universal binary, since the App Store measures the App Clip that it thins for one device. It never counts less than the App Store, whose thinning also keeps only the images of the device from the asset catalogs."""
        return sum(AppClip.thinned(path) for path in sorted(folder.rglob("*")) if path.is_file() and not path.is_symlink())

    @staticmethod
    def thinned(path: Path) -> int:
        """The size of a file, or of the largest slice of a universal Mach-O file."""
        size = path.stat().st_size
        with path.open("rb") as file:
            header = file.read(8)
            if len(header) < 8:
                return size
            magic, count = struct.unpack(">II", header)
            if magic not in (AppClip.FAT, AppClip.FAT_64):
                return size
            layout = ">iiII4x" if magic == AppClip.FAT else ">iiQQ8x"
            entries = file.read(struct.calcsize(layout) * count)

        if len(entries) < struct.calcsize(layout) * count:
            return size
        slices = [struct.unpack_from(layout, entries, index * struct.calcsize(layout)) for index in range(count)]
        # A file whose slices lie outside it is no universal binary, whatever its first bytes are.
        if not slices or any(offset + length > size for _, _, offset, length in slices):
            return size
        return max(length for _, _, _, length in slices)
