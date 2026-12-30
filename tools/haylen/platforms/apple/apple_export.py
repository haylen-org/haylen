import datetime
import shutil
from pathlib import Path

from haylen.core.errors.build_error import BuildError
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.folders import Folders
from haylen.core.repository import Repository
from haylen.core.schema_validator import SchemaValidator
from haylen.core.tooling_context import ToolingContext
from haylen.model.build_product import BuildProduct
from haylen.platforms.apple.app_bundle import AppBundle
from haylen.platforms.apple.apple_credentials import AppleCredentials
from haylen.platforms.apple.apple_project import AppleProject
from haylen.platforms.apple.property_lists import PropertyLists
from haylen.platforms.apple.xcode_target import XcodeTarget


class AppleExport:
    """The package formats `ipa` of the apps of devices and `pkg` of the Mac App Store, which Xcode exports from an archive and signs for where they go. The archive holds the app that the build made and the verification checked, with its symbols, so nothing compiles a second time, and Xcode signs with the certificates of the team, in the cloud when the environment names the key of the App Store Connect API."""

    IPA = "ipa"
    PKG = "pkg"
    METHOD = "method"
    # Where an app of a device goes: the store with TestFlight, the registered devices of testers, the devices of a company and the registered devices of the team with a debugger.
    METHODS = ("app-store-connect", "release-testing", "enterprise", "debugging")

    def __init__(self, context: ToolingContext, credentials: AppleCredentials, target: XcodeTarget, project: AppleProject) -> None:
        self.context = context
        self.credentials = credentials
        self.target = target
        self.team = project.team()
        self.provisioning = project.provisioning()

    @staticmethod
    def method(format_name: str, options: dict[str, object]) -> str:
        """Where the package goes, which the option `method` names for an `ipa`, while a `pkg` goes to the store alone."""
        if format_name == AppleExport.PKG:
            return AppleExport.METHODS[0]
        method = options.get(AppleExport.METHOD)
        if method not in AppleExport.METHODS:
            given = f'names "{method}"' if method is not None else "names none"
            raise InvalidOptionError(
                f'The format "{AppleExport.IPA}" signs an app for where it goes, and the command {given}. Name it with "--option {AppleExport.METHOD}=<method>", one of {SchemaValidator.choices(AppleExport.METHODS)}.'
            )
        return str(method)

    def package(self, product: BuildProduct, format_name: str, method: str, output: Path) -> Path:
        staging = product.prepared.folders.root / "packages" / format_name
        Folders.remove(staging)
        archive = self.archive(product, staging / "App.xcarchive")
        options = staging / "ExportOptions.plist"
        # Xcode would otherwise raise the build number of an upload by itself, which "build" of `haylen.json` owns.
        options.write_bytes(PropertyLists.dumps({"method": method, "destination": "export", "signingStyle": "automatic", "teamID": self.team, "manageAppVersionAndBuildNumber": False}))
        exported = staging / "exported"
        # The key of the API lets Xcode reach the account of the team, which a signing with what this Mac has never does.
        account = self.credentials.xcode() if self.provisioning.updates else []
        self.provisioning.run(["xcodebuild", "-exportArchive", "-archivePath", archive, "-exportPath", exported, "-exportOptionsPlist", options, *account], self.team)
        found = sorted(exported.glob(f"*.{format_name}"))
        if not found:
            raise BuildError(f'Xcode exported no ".{format_name}" into `{Repository.shown(exported)}`, although it succeeded. Its output in the log of the command shows why.')
        output.mkdir(parents=True, exist_ok=True)
        package = output / f"{product.path.stem}-{product.prepared.product.app.version}-{self.target.platform}.{format_name}"
        shutil.copy2(found[0], package)
        return package

    def archive(self, product: BuildProduct, folder: Path) -> Path:
        """Writes the archive of Xcode of the built app: the app, its symbols and the property list that names both."""
        self.context.process.run(["ditto", product.path, folder / "Products" / "Applications" / product.path.name])
        for dsym in sorted(product.prepared.folders.symbols.glob("*.dSYM")):
            self.context.process.run(["ditto", dsym, folder / "dSYMs" / dsym.name])
        app = product.prepared.product.app
        properties = {
            "ApplicationPath": f"Applications/{product.path.name}",
            "Architectures": sorted(AppBundle(self.context, product.path, self.target.runs_on_mac).architectures()),
            "CFBundleIdentifier": app.identifier,
            "CFBundleShortVersionString": app.version,
            "CFBundleVersion": str(app.build),
            "Team": self.team,
        }
        info = {"ApplicationProperties": properties, "ArchiveVersion": 2, "CreationDate": datetime.datetime.now(datetime.UTC).replace(tzinfo=None), "Name": product.path.stem, "SchemeName": "App"}
        folder.mkdir(parents=True, exist_ok=True)
        (folder / "Info.plist").write_bytes(PropertyLists.dumps(info))
        return folder
