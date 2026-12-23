from pathlib import Path

import numpy


class RadianceImage:
    """Writes linear light as a Radiance `.hdr` file, the image of high dynamic range that the engine loads as a texture, with the runs of its rows packed."""

    # The longest run and the longest list of single bytes that one count of a packed row holds.
    LONGEST_RUN = 127
    LONGEST_LIST = 128
    # A run shorter than this takes no fewer bytes than its single bytes.
    SHORTEST_RUN = 4

    @staticmethod
    def write(path: Path, light: numpy.ndarray) -> None:
        """Writes the rows of `light`, an array of height, width and the three channels red, green and blue, from the top down."""
        height, width, _ = light.shape
        rows = RadianceImage.encode(light)
        packed = bytearray(f"#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y {height} +X {width}\n".encode())
        for row in rows:
            packed += bytes((2, 2, width >> 8, width & 0xFF))
            for channel in range(4):
                packed += RadianceImage.pack(row[:, channel].tobytes())
        path.write_bytes(packed)

    @staticmethod
    def encode(light: numpy.ndarray) -> numpy.ndarray:
        """The four bytes of each pixel: its three channels as shares of a power of two that they have in common, and the exponent of that power."""
        _, exponent = numpy.frexp(light.max(axis=2))
        shares = numpy.floor(numpy.ldexp(light, (8 - exponent)[..., None])).clip(0, 255)
        return numpy.concatenate((shares, (exponent + 128)[..., None]), axis=2).astype(numpy.uint8)

    @staticmethod
    def pack(values: bytes) -> bytes:
        """Packs one channel of a row: a count above 128 repeats the byte after it, and another count takes that many bytes as they are."""
        packed = bytearray()
        single = bytearray()
        start = 0
        while start < len(values):
            end = start + 1
            while end < len(values) and values[end] == values[start] and end - start < RadianceImage.LONGEST_RUN:
                end += 1
            if end - start >= RadianceImage.SHORTEST_RUN:
                packed += RadianceImage.pack_list(single) + bytes((128 + end - start, values[start]))
                single.clear()
            else:
                single += values[start:end]
            start = end
        return bytes(packed + RadianceImage.pack_list(single))

    @staticmethod
    def pack_list(values: bytearray) -> bytes:
        packed = bytearray()
        for start in range(0, len(values), RadianceImage.LONGEST_LIST):
            part = values[start : start + RadianceImage.LONGEST_LIST]
            packed += bytes((len(part),)) + part
        return bytes(packed)
