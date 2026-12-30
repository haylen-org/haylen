from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.schema_validator import SchemaValidator
from haylen.core.tooling_context import ToolingContext
from haylen.model.build_product import BuildProduct
from haylen.model.configuration import Configuration
from haylen.model.package_request import PackageRequest
from haylen.model.resolved_product import ResolvedProduct
from haylen.platforms.apple.apple_credentials import AppleCredentials
from haylen.platforms.apple.apple_disk_image import AppleDiskImage
from haylen.platforms.apple.apple_export import AppleExport
from haylen.platforms.apple.apple_platform import ApplePlatform
from haylen.platforms.apple.apple_signing import AppleSigning


class ApplePackages:
    """The package formats of an Apple app: the disk image and the package of the Mac App Store of a Mac app, and the archive of an app of a device."""

    def __init__(self, context: ToolingContext, product: ResolvedProduct) -> None:
        self.context = context
        self.product = product
        self.target = ApplePlatform.named(product.target_name)
        self.credentials = AppleCredentials.of(context.environment)
        self.signing = AppleSigning(context, product.primary, self.target)

    @property
    def formats(self) -> tuple[str, ...]:
        if self.target.runs_on_mac:
            return AppleDiskImage.FORMAT, AppleExport.PKG
        return (AppleExport.IPA,) if self.target.device else ()

    def check(self, request: PackageRequest) -> None:
        """Fails for a format that the target has not, for a build that no package ships and for an option or a credential that the format lacks."""
        name = self.target.name
        if not self.formats:
            raise InvalidOptionError(f'The target "{name}" is a simulator, whose apps run on Macs alone, so it has no package. Name the target of the device.')
        if request.format not in self.formats:
            raise InvalidOptionError(f'The target "{name}" packages apps as {SchemaValidator.choices(self.formats)}, not as "{request.format}".')
        if self.product.configuration is not Configuration.RELEASE:
            raise InvalidOptionError(f'The packages of an app ship its Release build, and the command builds "{self.product.configuration.value}". Leave out "--config", or name "Release".')
        unknown = sorted(set(request.options) - ({AppleExport.METHOD} if request.format == AppleExport.IPA else set()))
        if unknown:
            raise InvalidOptionError(f'The format "{request.format}" has no option "{unknown[0]}".')
        if request.format == AppleDiskImage.FORMAT:
            AppleDiskImage(self.context, self.credentials).check()
            self.check_disk_image()
            return
        AppleExport.method(request.format, dict(request.options))
        self.product.app.require_identifier(f'The format "{request.format}" needs an identifier that Apple registers for your team')
        assert self.signing.team()
        assert self.signing.provisioning()

    def check_disk_image(self) -> None:
        """Stops for an app that signs with a team for its entitlements, whose profile of development opens the app only on the Macs of the team, while a disk image is for every Mac."""
        if self.signing.signs_mac_with_team():
            named = ", ".join(f'"{entitlement}"' for entitlement in self.signing.restricted())
            raise InvalidOptionError(
                f'The format "{AppleDiskImage.FORMAT}" takes no app with {named}, since macOS opens it only with a provisioning profile, which a disk image of Haylen does not carry. Package the app as "{AppleExport.PKG}", or build the disk image without the team, which leaves those entitlements out.'
            )

    def package(self, product: BuildProduct, request: PackageRequest) -> tuple[str, ...]:
        if request.format == AppleDiskImage.FORMAT:
            return (str(AppleDiskImage(self.context, self.credentials).package(product, request.output)),)
        method = AppleExport.method(request.format, dict(request.options))
        return (str(AppleExport(self.context, self.credentials, self.target, self.signing).package(product, request.format, method, request.output)),)
