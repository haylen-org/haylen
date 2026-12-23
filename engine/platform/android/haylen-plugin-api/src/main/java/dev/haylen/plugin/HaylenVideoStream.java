package dev.haylen.plugin;

import android.graphics.Bitmap;
import android.hardware.HardwareBuffer;
import android.os.ParcelFileDescriptor;
import java.nio.ByteBuffer;

// A video stream that a plugin opens with `HaylenPluginContext.openVideoStream` and pushes frames into from any thread, such as the frames of a camera or a video decoder, which the app draws through `handle:videoStream(name)`. The engine keeps only the newest frame and uploads it once per frame at most. The stream belongs to the process, so it stays valid for good.
public interface HaylenVideoStream {
    // The layout of the pixels: four bytes per pixel in the order the name gives.
    enum Format {
        RGBA8,
        BGRA8
    }

    // How a plugin opens a video stream: the layout of the pixels it pushes and the size of the stream until its first frame, 0 by 0 by default.
    final class Options {
        private final Format format;
        private final int width;
        private final int height;

        public Options(Format format, int width, int height) {
            this.format = format;
            this.width = width;
            this.height = height;
        }

        public Options(Format format) {
            this(format, 0, 0);
        }

        public Format format() {
            return format;
        }

        public int width() {
            return width;
        }

        public int height() {
            return height;
        }
    }

    // Pushes a frame of `width` by `height` pixels in the format of the stream from the remaining bytes of the buffer, whose rows start `stride` bytes apart. A direct buffer crosses without a copy. Throws an `IllegalArgumentException` for a size that is not positive, a stride shorter than a row or a buffer that holds fewer bytes than the frame.
    void push(ByteBuffer pixels, int width, int height, int stride, double timestamp);

    // Pushes the pixels of a bitmap of `Bitmap.Config.ARGB_8888`, which Android keeps as RGBA bytes, into a stream of the format `RGBA8`. Throws an `IllegalArgumentException` for a bitmap of another config and an `IllegalStateException` for a stream of the format `BGRA8` or a recycled bitmap.
    void push(Bitmap bitmap, double timestamp);

    // Shows a frame of a hardware buffer with the usage `HardwareBuffer.USAGE_GPU_SAMPLED_IMAGE` without copying its pixels on the CPU, whatever the format of the stream: colors of `HardwareBuffer.RGBA_8888`, such as a frame that the plugin drew, or the video of `HardwareBuffer.YCBCR_420_888` and `HardwareBuffer.YCBCR_P010` and of the formats of the driver, such as `ImageFormat.PRIVATE`, that a camera or a decoder gives its images, which the engine shows in 8 bits. A hardware buffer keeps no dataspace that an app reads, so the producer names the `DataSpace` of the frame, such as `Image.getDataSpace()` of an image of an `ImageReader` from Android 13 on, and the colors of its video convert with the standard and the range that it names, while a standard or a range that it leaves unspecified, as `DataSpace.DATASPACE_UNKNOWN` leaves both, converts as the driver picks for the buffer. OpenGL ES always converts as the driver picks, since it takes no standard and no range of the frame. The fence signals once the producer finished writing the buffer, null for a finished buffer. The plugin keeps the buffer as it is and the fence open until the engine runs `released`, on the thread that lets go of the buffer once the GPU read it last, so a pool hands the buffer out again only then. Throws an `IllegalArgumentException` for a buffer of another format or usage, and the engine reports an error for a buffer that the graphics API of the app does not import, after it ran `released`.
    void push(HardwareBuffer buffer, ParcelFileDescriptor fence, int dataSpace, double timestamp, Runnable released);
}
