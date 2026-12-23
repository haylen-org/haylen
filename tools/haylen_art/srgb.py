class Srgb:
    """Turns colors between sRGB, in which a person picks them, and linear light, in which glTF and Blender store them."""

    @staticmethod
    def decode(value: float) -> float:
        """Returns a channel of sRGB from 0 to 1 in linear light."""
        return value / 12.92 if value <= 0.04045 else ((value + 0.055) / 1.055) ** 2.4

    @staticmethod
    def encode(value: float) -> float:
        """Returns a channel of linear light in sRGB."""
        return value * 12.92 if value <= 0.0031308 else 1.055 * value ** (1 / 2.4) - 0.055

    @staticmethod
    def linear_color(color: tuple) -> tuple:
        """Returns a color of sRGB in linear light with an alpha of one, as glTF and Blender store the colors of vertices."""
        return (*(Srgb.decode(value) for value in color), 1.0)

    @staticmethod
    def linear_factors(color: str) -> list[float]:
        """Returns the linear red, green and blue of a color written as `#RRGGBB`, with five decimals, as the factors of the materials of glTF."""
        return [round(Srgb.decode(int(color[index : index + 2], 16) / 255), 5) for index in (1, 3, 5)]
