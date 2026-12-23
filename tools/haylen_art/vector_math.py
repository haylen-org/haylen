import math


class VectorMath:
    """The math of the vectors and the rotations of the models that the scripts of the samples write, on plain tuples of three numbers in the axes of glTF."""

    @staticmethod
    def normalize(vector: tuple) -> tuple:
        length = math.sqrt(sum(component * component for component in vector))
        return tuple(component / length for component in vector)

    @staticmethod
    def cross(a: tuple, b: tuple) -> tuple:
        return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])

    @staticmethod
    def dot(a: tuple, b: tuple) -> float:
        return sum(x * y for x, y in zip(a, b, strict=True))

    @staticmethod
    def axis_angle(axis: tuple, angle: float) -> list[float]:
        """Returns the quaternion of a turn around an axis, with seven decimals, as the nodes of glTF store it."""
        x, y, z = VectorMath.normalize(axis)
        sine = math.sin(angle / 2)
        return [round(x * sine, 7), round(y * sine, 7), round(z * sine, 7), round(math.cos(angle / 2), 7)]

    @staticmethod
    def look_rotation(eye: tuple, target: tuple, up: tuple = (0, 1, 0)) -> list[float]:
        """Returns the rotation that turns the negative `z` axis of a node at `eye` toward `target`, as cameras and lights of glTF look."""
        back = VectorMath.normalize(tuple(eye[axis] - target[axis] for axis in range(3)))
        right = VectorMath.normalize(VectorMath.cross(up, back))
        upward = VectorMath.cross(back, right)
        m00, m11, m22 = right[0], upward[1], back[2]
        trace = m00 + m11 + m22
        if trace > 0:
            s = math.sqrt(trace + 1) * 2
            quaternion = ((upward[2] - back[1]) / s, (back[0] - right[2]) / s, (right[1] - upward[0]) / s, s / 4)
        elif m00 > m11 and m00 > m22:
            s = math.sqrt(1 + m00 - m11 - m22) * 2
            quaternion = (s / 4, (upward[0] + right[1]) / s, (back[0] + right[2]) / s, (upward[2] - back[1]) / s)
        elif m11 > m22:
            s = math.sqrt(1 + m11 - m00 - m22) * 2
            quaternion = ((upward[0] + right[1]) / s, s / 4, (back[1] + upward[2]) / s, (back[0] - right[2]) / s)
        else:
            s = math.sqrt(1 + m22 - m00 - m11) * 2
            quaternion = ((back[0] + right[2]) / s, (back[1] + upward[2]) / s, s / 4, (right[1] - upward[0]) / s)
        return [round(value, 7) for value in VectorMath.normalize(quaternion)]
