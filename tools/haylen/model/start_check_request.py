from dataclasses import dataclass

from haylen.model.product_request import ProductRequest


@dataclass(frozen=True)
class StartCheckRequest:
    """How `app check` asks a backend to check that an app starts and ends as it should: the product that the check starts, the device by the identifier that `haylen devices` lists, or the default one, and the graphics API that the app draws through alone, or every API that the check knows when it names none."""

    product: ProductRequest
    device: str | None
    graphics_api: str | None
