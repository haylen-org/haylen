import json
import tempfile
from pathlib import Path

from haylen.core.errors.build_error import BuildError
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.folders import Folders
from haylen.core.tooling_context import ToolingContext
from haylen.model.build_product import BuildProduct
from haylen.platforms.apple.app_bundle import AppBundle
from haylen.platforms.apple.apple_credentials import AppleCredentials
from haylen.platforms.apple.property_lists import PropertyLists


class AppleDiskImage:
    """The package format `dmg`, the disk image from which a person copies a Mac app into Applications. With a Developer ID identity the app and the image are signed, notarized and stapled, so they open on every Mac, also without a connection. Without one the image holds the app as this Mac built it, signed ad hoc, which only this Mac opens without a warning."""

    FORMAT = "dmg"
    # The bound of the notary, which mostly answers within minutes.
    NOTARY_TIMEOUT = "2h"
    ACCEPTED = "Accepted"
    # The entitlement of a build that a debugger may attach to, which the notary refuses.
    DEBUGGED = "com.apple.security.get-task-allow"
    # The bundles inside an app that carry a signature of their own.
    NESTED = frozenset({".app", ".appex", ".bundle", ".framework", ".xpc"})

    def __init__(self, context: ToolingContext, credentials: AppleCredentials) -> None:
        self.context = context
        self.credentials = credentials

    def check(self) -> None:
        """Stops before the build for an identity without the key of the notary, whose image every other Mac would refuse."""
        if self.credentials.identity is not None and self.credentials.key is None:
            names = f'"{AppleCredentials.KEY}", "{AppleCredentials.KEY_ID}" and "{AppleCredentials.ISSUER}"'
            raise InvalidOptionError(
                f'The variable "{AppleCredentials.IDENTITY}" names an identity, and macOS opens what it signs only once Apple notarized it. Name the key of the App Store Connect API in {names} too.'
            )

    def package(self, product: BuildProduct, output: Path) -> Path:
        name = product.path.stem
        staging = product.prepared.folders.root / "packages" / AppleDiskImage.FORMAT
        Folders.remove(staging)
        content = staging / "image"
        content.mkdir(parents=True)
        app = content / product.path.name
        self.context.process.run(["ditto", product.path, app])
        if self.credentials.identity is not None:
            self.sign_app(app)
            archive = staging / f"{name}.zip"
            self.context.process.run(["ditto", "-c", "-k", "--keepParent", app, archive])
            self.notarize(archive, app)

        (content / "Applications").symlink_to("/Applications")
        image = output / f"{name}-{product.prepared.product.app.version}.dmg"
        output.mkdir(parents=True, exist_ok=True)
        self.context.process.run(["hdiutil", "create", "-volname", name, "-srcfolder", content, "-ov", "-format", "UDZO", image])
        if self.credentials.identity is not None:
            self.context.process.run(["codesign", "--force", "--timestamp", "--sign", self.credentials.identity, image])
            self.notarize(image, image)
        else:
            self.context.terminal.warning(
                f'The disk image is signed ad hoc, since the environment names no identity in "{AppleCredentials.IDENTITY}". Other Macs refuse its app until the person allows it in the settings of the system.'
            )
        return image

    def sign_app(self, app: Path) -> None:
        """Signs the code of the app from the inside out, since the signature of a bundle covers those inside it, each bundle with the entitlements that the build gave it."""
        bundles = [path for path in app.rglob("*") if path.suffix in AppleDiskImage.NESTED and path.is_dir() and not path.is_symlink()]
        main = AppBundle(self.context, app, True)
        executables = {main.executable, *(AppBundle(self.context, path, True).executable for path in bundles if (path / "Contents" / "Info.plist").is_file())}
        libraries = [path for path in main.binaries() if path not in executables]
        for path in sorted([*bundles, *libraries], key=lambda path: len(path.parts), reverse=True):
            self.sign(path)
        self.sign(app)

    def sign(self, path: Path) -> None:
        command: list[object] = ["codesign", "--force", "--options", "runtime", "--timestamp", "--sign", self.credentials.identity]
        with tempfile.TemporaryDirectory() as folder:
            if (path / "Contents" / "Info.plist").is_file():
                entitlements = AppBundle(self.context, path, True).entitlements()
                entitlements.pop(AppleDiskImage.DEBUGGED, None)
                file = Path(folder) / "entitlements.plist"
                file.write_bytes(PropertyLists.dumps(entitlements))
                command += ["--entitlements", file]
            self.context.process.run([*command, path])

    def notarize(self, file: Path, stapled: Path) -> None:
        """Sends a file to the notary, waits for its answer and staples the ticket to what the person opens, or fails with what the notary found."""
        self.context.terminal.step(f'Waiting for the notary of Apple to check "{file.name}"')
        options = self.credentials.notary()
        answer = json.loads(self.context.process.capture(["xcrun", "notarytool", "submit", file, *options, "--wait", "--timeout", AppleDiskImage.NOTARY_TIMEOUT, "--output-format", "json"]))
        if answer.get("status") != AppleDiskImage.ACCEPTED:
            details = self.context.process.capture(["xcrun", "notarytool", "log", str(answer.get("id")), *options])
            raise BuildError(f'The notary of Apple answered "{answer.get("status")}" for "{file.name}". Its report below names each file and what to change.', details=details.strip())
        self.context.process.run(["xcrun", "stapler", "staple", stapled])
