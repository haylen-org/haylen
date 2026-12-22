from haylen.model.resolved_product import ResolvedProduct
from haylen.platforms.android.android_contributions import AndroidContributions


class AndroidAutomotiveApp:
    """The descriptor through which Android Auto and Android Automotive OS learn what the app shows in a car: the uses that the `android.automotiveUses` contributions of the plugins give, such as `media` of a media browser and `template` of a car app service, joined into one `automotive_app_desc.xml` that the meta-data `com.google.android.gms.car.application` of the application names, so the plugins of several kinds of car app live in one app. An app whose plugins give no use has neither."""

    FILE = "app/src/main/res/xml/automotive_app_desc.xml"
    META_DATA = "com.google.android.gms.car.application"

    @staticmethod
    def uses(product: ResolvedProduct) -> tuple[str, ...]:
        """The uses of every plugin of the app, each once, in the order of the plugins."""
        uses: dict[str, None] = {}
        for contribution in product.primary.of_type(AndroidContributions.AUTOMOTIVE_USES):
            uses |= dict.fromkeys(str(use) for use in contribution.field("uses"))
        return tuple(uses)

    @staticmethod
    def files(product: ResolvedProduct) -> dict[str, bytes]:
        uses = AndroidAutomotiveApp.uses(product)
        if not uses:
            return {}
        lines = [
            '<?xml version="1.0" encoding="utf-8"?>',
            "<!-- The Android backend of Haylen joins what the app shows in a car from the android.automotiveUses contributions of its plugins. -->",
            "<automotiveApp>",
            *(f'    <uses name="{use}" />' for use in uses),
            "</automotiveApp>",
        ]
        return {AndroidAutomotiveApp.FILE: ("\n".join(lines) + "\n").encode()}

    @staticmethod
    def meta_data(product: ResolvedProduct) -> str:
        """The meta-data of the application that names the descriptor, or nothing for an app whose plugins give no use."""
        if not AndroidAutomotiveApp.uses(product):
            return ""
        return "\n".join(
            [
                "        <!-- Android Auto and Android Automotive OS read what the app shows in a car from this descriptor, which joins the uses of the plugins. -->",
                "        <meta-data",
                f'            android:name="{AndroidAutomotiveApp.META_DATA}"',
                '            android:resource="@xml/automotive_app_desc" />',
            ]
        )
