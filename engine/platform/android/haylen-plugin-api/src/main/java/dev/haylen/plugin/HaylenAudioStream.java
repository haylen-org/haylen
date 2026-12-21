package dev.haylen.plugin;

// An audio stream that a plugin opens with `HaylenPluginContext.openAudioStream` and pushes interleaved samples into from one thread at a time, such as a microphone, a synthesized voice or decoded network audio, which the app plays through `handle:audioStream(name)`. The samples fill a lock-free ring that the mixer reads. The stream belongs to the process, so it stays valid for good.
public interface HaylenAudioStream {
    // The samples: 32-bit floats from -1 to 1 or 16-bit integers.
    enum Format {
        FLOAT32,
        INT16
    }

    // How a plugin opens an audio stream: its sample rate, its channels, the format of its samples and the frames that its ring holds.
    final class Options {
        private final int sampleRate;
        private final int channels;
        private final Format format;
        private final int capacity;

        public Options(int sampleRate, int channels, Format format, int capacity) {
            this.sampleRate = sampleRate;
            this.channels = channels;
            this.format = format;
            this.capacity = capacity;
        }

        public int sampleRate() {
            return sampleRate;
        }

        public int channels() {
            return channels;
        }

        public Format format() {
            return format;
        }

        public int capacity() {
            return capacity;
        }
    }

    // Pushes the first `frames` interleaved frames of the samples and returns how many fit into the ring, which drops the rest while it is full. The array crosses without a copy. Throws an `IllegalArgumentException` for more frames than the samples hold and an `IllegalStateException` for a stream of the format `INT16`.
    int push(float[] samples, int frames);

    // The same for a stream of the format `INT16`, and an `IllegalStateException` for a stream of the format `FLOAT32`.
    int push(short[] samples, int frames);
}
