from collections.abc import Mapping, Sequence

from haylen.core.errors.invalid_contribution_error import InvalidContributionError
from haylen.plugins.merged_contribution import MergedContribution


class AppleScenes:
    """The scenes of roles of the system that plugins run with their `appleScene` contributions, such as the car display of CarPlay, as layers of the scene manifest of the Info.plist. Each configuration takes the id of its plugin as its name, which the runtime gives the configuration that it answers UIKit with."""

    MANIFEST = "UIApplicationSceneManifest"
    CONFIGURATIONS = "UISceneConfigurations"
    # The roles whose scenes the engine runs itself, the window of the app and the external displays, which the runtime keeps in `platform::PluginScenes::kEngineRoles`.
    ENGINE_ROLES = ("UIWindowSceneSessionRoleApplication", "UIWindowSceneSessionRoleExternalDisplayNonInteractive")

    @staticmethod
    def layers(scenes: Sequence[MergedContribution]) -> list[tuple[str, Mapping[str, object]]]:
        """One layer of the Info.plist for each scene, with the plugin that declares it as its origin. A scene of a role of the engine stops the preparation with its plugin named."""
        layers: list[tuple[str, Mapping[str, object]]] = []
        for scene in scenes:
            role = str(scene.fields["role"])
            owner = scene.owners[0]
            if role in AppleScenes.ENGINE_ROLES:
                raise InvalidContributionError(
                    f'The plugin "{owner}" at `{scene.origins[0]}` declares a scene of the role "{role}", which the engine runs itself. Remove that "appleScene" contribution, since a plugin runs only the scenes of other roles, such as the car display of CarPlay.',
                    origin=scene.origins[0],
                )
            configuration = {"UISceneConfigurationName": owner, "UISceneDelegateClassName": scene.fields["delegateClass"], "UISceneClassName": scene.fields["sceneClass"]}
            layers.append((f'"{owner}" at `{scene.origins[0]}`', {AppleScenes.MANIFEST: {AppleScenes.CONFIGURATIONS: {role: [configuration]}}}))
        return layers
