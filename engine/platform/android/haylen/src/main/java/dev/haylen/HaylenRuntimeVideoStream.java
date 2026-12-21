package dev.haylen;

import android.graphics.Bitmap;
import dev.haylen.plugin.HaylenVideoStream;
import java.nio.ByteBuffer;

// The video stream of a plugin over the stream of the engine, whose natives push the frames.
final class HaylenRuntimeVideoStream implements HaylenVideoStream {
    private final long stream;

    private HaylenRuntimeVideoStream(long stream) {
        this.stream = stream;
    }

    // Opens the stream once and returns it again with the same format, and throws an `IllegalArgumentException` for an empty name, a negative size or a stream of the name that is open with another format.
    static HaylenVideoStream open(String plugin, String name, HaylenVideoStream.Options options) {
        try {
            return new HaylenRuntimeVideoStream(nativeOpen(HaylenBridge.utf8(plugin), HaylenBridge.utf8(name), options.format().ordinal(), options.width(), options.height()));
        } catch (UnsatisfiedLinkError error) {
            throw new IllegalStateException("A plugin opens streams once the first activity loaded the engine library, not before.", error);
        }
    }

    @Override
    public void push(ByteBuffer pixels, int width, int height, int stride, double timestamp) {
        if (pixels.isDirect()) {
            nativePushBuffer(stream, pixels, pixels.position(), pixels.remaining(), width, height, stride, timestamp);
        } else {
            nativePushArray(stream, pixels.array(), pixels.arrayOffset() + pixels.position(), pixels.remaining(), width, height, stride, timestamp);
        }
    }

    @Override
    public void push(Bitmap bitmap, double timestamp) {
        nativePushBitmap(stream, bitmap, timestamp);
    }

    private static native long nativeOpen(byte[] plugin, byte[] name, int format, int width, int height);

    private static native void nativePushBuffer(long stream, ByteBuffer pixels, int offset, int length, int width, int height, int stride, double timestamp);

    private static native void nativePushArray(long stream, byte[] pixels, int offset, int length, int width, int height, int stride, double timestamp);

    private static native void nativePushBitmap(long stream, Bitmap bitmap, double timestamp);
}
