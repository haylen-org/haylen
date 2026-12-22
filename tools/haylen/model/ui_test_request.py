from dataclasses import dataclass

from haylen.model.product_request import ProductRequest


@dataclass(frozen=True)
class UiTestRequest:
    """How `app test` asks a backend to run the UI tests of an app: the product that the tests drive, the device by the identifier that `haylen devices` lists, or the default one, the devices of AWS Device Farm that run the tests instead of a device of this machine, the classes of the tests that run alone, or every class when it names none, and the watch that the tests of the watch app of a companion run on, or the watch paired with the device."""

    product: ProductRequest
    device: str | None
    device_farm: tuple[str, ...]
    classes: tuple[str, ...]
    watch: str | None = None
