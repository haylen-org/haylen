from haylen.model.app_languages import AppLanguages
from haylen.model.app_manifest import AppManifest


class AndroidLanguages:
    """The list of the languages of an Android app, from which the settings of Android 13 and later offer the person a language for the app alone."""

    FILE = "app/src/main/res/xml/haylen_languages.xml"
    RESOURCE = "@xml/haylen_languages"

    @staticmethod
    def files(app: AppManifest) -> dict[str, bytes]:
        """The resource with the languages of the app, or none for an app without them."""
        languages = AppLanguages.of(app)
        if not languages:
            return {}
        lines = [
            '<?xml version="1.0" encoding="utf-8"?>',
            '<locale-config xmlns:android="http://schemas.android.com/apk/res/android">',
            *(f'    <locale android:name="{language}" />' for language in languages),
            "</locale-config>",
            "",
        ]
        return {AndroidLanguages.FILE: "\n".join(lines).encode()}
