from enum import Enum, nonmember

from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.model.app_manifest import AppManifest
from haylen.model.plugin_part import PluginPart
from haylen.model.resolved_product import ResolvedProduct
from haylen.platforms.android.android_manifest_additions import AndroidManifestAdditions
from haylen.platforms.android.android_module_manifest import AndroidModuleManifest


class AndroidFormFactor(Enum):
    """The devices that one Android build runs on, which the package formats of its build profile choose. A build runs on phones, tablets and Android TV from one APK and packages as `bundle`, unless its profile ships the format `wear` of the watches of Wear OS or `automotive` of the cars of Android Automotive OS, whose stores take a build of their own that requires the hardware of those devices, so the same app builds once with each profile. Each one holds its package format, its devices in words, the hardware feature that its manifest requires, the permissions and the Android libraries of the engine that it adds, the meta-data of its application and how many ranges of version codes lie under its own."""

    DEFAULT = ("bundle", "phones, tablets and Android TV", None, (), (), (), 0)
    # The observer of the ambient mode of Wear OS in the library `haylen-wear` holds the screen on with the normal permission `WAKE_LOCK`, and the meta-data marks an app for watches that runs without an app on a paired phone.
    WEAR = ("wear", "the watches of Wear OS", "android.hardware.type.watch", ("android.permission.WAKE_LOCK",), ("haylen-wear",), ("com.google.android.wearable.standalone",), 1)
    AUTOMOTIVE = ("automotive", "the cars of Android Automotive OS", "android.hardware.type.automotive", (), (), (), 2)

    # The actions of the services through which a car shows an app without its activity: the media center of the car binds the media browser of a media app, and the host of the Car App Library binds the car app service of an app of templates.
    CAR_SERVICES = nonmember(
        frozenset({"android.media.browse.MediaBrowserService", "androidx.media3.session.MediaLibraryService", "androidx.media3.session.MediaSessionService", "androidx.car.app.CarAppService"})
    )
    # The service of an app of templates, whose activity of the Car App Library opens from the launcher of the car.
    CAR_APP_SERVICE = nonmember("androidx.car.app.CarAppService")

    # The version codes that the builds for one kind of device take, a third of those that Google Play accepts.
    VERSION_CODES = nonmember(700_000_000)

    def __init__(self, package_format: str, devices: str, feature: str | None, permissions: tuple[str, ...], libraries: tuple[str, ...], meta_data: tuple[str, ...], version_range: int) -> None:
        self.package_format = package_format
        self.devices = devices
        self.feature = feature
        self.permissions = permissions
        self.libraries = libraries
        self.meta_data = meta_data
        self.version_range = version_range

    @staticmethod
    def of(product: ResolvedProduct) -> AndroidFormFactor:
        """The devices of a build, from the formats of its build profile, which name `wear` or `automotive` alone among the formats of Android bundles, since one build cannot be two of them."""
        app = product.app
        if app.profile is None:
            return AndroidFormFactor.DEFAULT
        named = [factor for factor in AndroidFormFactor if factor.package_format in app.profile.formats]
        if len(named) > 1:
            listed = " and ".join(f'"{factor.package_format}"' for factor in named)
            raise InvalidManifestError(
                f'The key "profiles.{app.profile.name}.formats" of `{app.origin}` names the Android formats {listed}, while each one packages a build for other devices. Give each format a profile of its own.',
                origin=app.origin,
            )
        return named[0] if named else AndroidFormFactor.DEFAULT

    def version_code(self, app: AppManifest) -> int:
        """The version code of the build of an app. The builds of one app for different devices share its application id, and Google Play takes each version code of an application id once, so the builds for watches and cars count in ranges of their own above the build number, which phones take as it is."""
        if self.version_range > 0 and app.build >= AndroidFormFactor.VERSION_CODES:
            raise InvalidManifestError(
                f'The "build" of `{app.origin}` is {app.build}, while an app with a build for {self.devices} takes one below {AndroidFormFactor.VERSION_CODES}, since Google Play accepts no version code above {3 * AndroidFormFactor.VERSION_CODES} and each kind of device needs codes of its own. Give the app a lower "build".',
                origin=app.origin,
            )
        return self.version_range * AndroidFormFactor.VERSION_CODES + app.build

    @property
    def is_television(self) -> bool:
        """Whether Android TV runs the build, which then lists it in the launcher of the TV with its banner."""
        return self is AndroidFormFactor.DEFAULT

    def has_launcher(self, product: ResolvedProduct) -> bool:
        """Whether the launcher of the devices lists the activity of the engine. A car lists a media app and an app of templates through the service of the plugin that the car binds to, so a build for cars whose plugins bring such a service, in the manifest of a module or in a contribution to the manifest of the app, leaves the activity out of the launcher."""
        if self is not AndroidFormFactor.AUTOMOTIVE:
            return True
        parts = [(plugin, plugin.part(PluginPart.ANDROID)) for plugin in product.plugins]
        manifests = [AndroidModuleManifest.root(plugin.folder / str(part.field("module"))) for plugin, part in parts if part is not None]
        manifests += AndroidManifestAdditions.of(product, AndroidManifestAdditions.APPLICATION).roots
        services = frozenset().union(*(AndroidModuleManifest.service_actions(manifest) for manifest in manifests))
        if AndroidFormFactor.CAR_APP_SERVICE in services and not any(AndroidModuleManifest.has_launcher(manifest) for manifest in manifests):
            app = product.app
            raise InvalidManifestError(
                f'A plugin of `{app.origin}` shows the app in cars through the templates of the Car App Library, while no plugin adds the activity of the templates to the launcher of the car, so nobody could open the app there. Turn that activity on in the parameters that the profile "{app.profile.name}" gives the plugin.',
                origin=app.origin,
            )
        return not services & AndroidFormFactor.CAR_SERVICES
