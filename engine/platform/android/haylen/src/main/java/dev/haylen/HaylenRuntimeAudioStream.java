package dev.haylen;

import dev.haylen.plugin.HaylenAudioStream;

// The audio stream of a plugin over the ring of the engine, whose natives push the samples.
final class HaylenRuntimeAudioStream implements HaylenAudioStream {
    private final long stream;

    private HaylenRuntimeAudioStream(long stream) {
        this.stream = stream;
    }

    // Opens the stream once and returns it again with the same rate, channels and format, and throws an `IllegalArgumentException` for an empty name, a rate, channel count or capacity below 1, or a stream of the name that is open with another rate, channel count or format.
    static HaylenAudioStream open(String plugin, String name, HaylenAudioStream.Options options) {
        try {
            return new HaylenRuntimeAudioStream(nativeOpen(HaylenBridge.utf8(plugin), HaylenBridge.utf8(name), options.sampleRate(), options.channels(), options.format().ordinal(), options.capacity()));
        } catch (UnsatisfiedLinkError error) {
            throw new IllegalStateException("A plugin opens streams once the first activity loaded the engine library, not before.", error);
        }
    }

    @Override
    public int push(float[] samples, int frames) {
        return nativePushFloats(stream, samples, frames);
    }

    @Override
    public int push(short[] samples, int frames) {
        return nativePushShorts(stream, samples, frames);
    }

    private static native long nativeOpen(byte[] plugin, byte[] name, int sampleRate, int channels, int format, int capacity);

    private static native int nativePushFloats(long stream, float[] samples, int frames);

    private static native int nativePushShorts(long stream, short[] samples, int frames);
}
