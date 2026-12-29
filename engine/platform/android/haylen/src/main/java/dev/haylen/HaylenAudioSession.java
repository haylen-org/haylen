package dev.haylen;

import android.content.Context;
import android.media.AudioAttributes;
import android.media.AudioFocusRequest;
import android.media.AudioManager;
import android.os.Handler;
import android.os.Looper;
import androidx.annotation.NonNull;
import androidx.lifecycle.DefaultLifecycleObserver;
import androidx.lifecycle.LifecycleOwner;

// The audio session of the app on Android, which the audio plugin sets whenever the requests of the app combine into another session. A session that does not mix with other apps holds the audio focus while the activity is resumed, and in the background while the app plays there, as an observer of its lifecycle, so the music of another app stops while it plays, and a session that mixes, such as the ambient session of an app that plays nothing yet, holds none. The voice mode puts the audio of the device in the mode of a call while the activity is resumed. When another app takes the focus, such as a phone call or an alarm, the sound of the app is interrupted until the focus comes back, while the app itself goes on. A request that the system delays or refuses, such as during a call, interrupts the sound as well, and a delayed one ends the interruption once the system grants it. A lasting loss, such as music that the player starts in another app, or a refused request keeps the sound interrupted until the session asks again, when the app comes back to the foreground, asks for another session or asks for the sound itself, such as at the play of the controls of the system. A loss that lets the app play quieter needs nothing, since the system lowers the volume itself.
final class HaylenAudioSession implements AudioManager.OnAudioFocusChangeListener, DefaultLifecycleObserver {
    private static final Handler mainThread = new Handler(Looper.getMainLooper());

    // The session of the process, which `HaylenProcess` keeps: what the app asks for, which the main thread reads, and the session of the activity that lives now.
    static final class State {
        private boolean active;
        private boolean mixWithOthers = true;
        private boolean playback;
        private boolean voice;
        private HaylenAudioSession current;
    }

    private final AudioManager manager;
    private boolean resumed;
    private boolean interrupted;
    private boolean communication;
    private AudioFocusRequest held;

    HaylenAudioSession(Context context) {
        manager = context.getSystemService(AudioManager.class);
        state().current = this;
    }

    // Called from the frame thread whenever the requests of the app combine into another session, and answered on the main thread, where the lifecycle of the activity runs.
    static void apply(boolean active, boolean mixWithOthers, boolean playback, boolean voice) {
        mainThread.post(() -> {
            State state = state();
            state.active = active;
            state.mixWithOthers = mixWithOthers;
            state.playback = playback;
            state.voice = voice;
            if (state.current != null) {
                state.current.update();
            }
        });
    }

    // Called on the main thread when the person asks the app to play while another app has the focus, and returns whether the app has the sound now. A focus that the system grants later ends the interruption then.
    static boolean endInterruption() {
        HaylenAudioSession current = state().current;
        return current != null && current.askAgain(state());
    }

    // A focus that is granted right away also ends an interruption that happened while the app was away.
    @Override
    public void onResume(@NonNull LifecycleOwner owner) {
        resumed = true;
        update();
    }

    // An app that plays in the background keeps the focus there, so another app that takes it interrupts the sound.
    @Override
    public void onPause(@NonNull LifecycleOwner owner) {
        resumed = false;
        update();
    }

    // The session of an activity that ends lets go of everything it held, while the next activity holds what the app asks for again.
    @Override
    public void onDestroy(@NonNull LifecycleOwner owner) {
        resumed = false;
        abandon(false);
        setCommunication(false);
        if (state().current == this) {
            state().current = null;
        }
    }

    @Override
    public void onAudioFocusChange(int change) {
        if (change == AudioManager.AUDIOFOCUS_GAIN) {
            setInterrupted(false);
        } else if (change == AudioManager.AUDIOFOCUS_LOSS_TRANSIENT) {
            setInterrupted(true);
        } else if (change == AudioManager.AUDIOFOCUS_LOSS) {
            held = null;
            setInterrupted(true);
        }
    }

    private void update() {
        State state = state();
        boolean present = isPresent();
        if (!present || !needsFocus(state)) {
            abandon(present);
        } else {
            request(state);
        }

        setCommunication(resumed && state.active && state.voice);
    }

    private boolean askAgain(State state) {
        if (!isPresent()) {
            return false;
        }

        if (!needsFocus(state)) {
            abandon(true);
            return true;
        }

        if (held != null) {
            manager.abandonAudioFocusRequest(held);
            held = null;
        }

        request(state);
        return !interrupted;
    }

    // An app plays while its activity is resumed, and in the background while it plays there.
    private boolean isPresent() {
        return resumed || HaylenBackgroundAudio.isEnabled();
    }

    private static boolean needsFocus(State state) {
        return state.active && !state.mixWithOthers;
    }

    // A session that mixes again lets go of the focus and of an interruption with it, since the app now plays along with the app that took it, while a pause keeps the interruption until the next resume asks again.
    private void abandon(boolean present) {
        if (held != null) {
            manager.abandonAudioFocusRequest(held);
            held = null;
        }

        if (present) {
            setInterrupted(false);
        }
    }

    private void request(State state) {
        AudioFocusRequest wanted = focusRequest(state);
        if (held != null && held.getAudioAttributes().equals(wanted.getAudioAttributes())) {
            return;
        }

        if (held != null) {
            manager.abandonAudioFocusRequest(held);
        }

        held = wanted;
        int result = manager.requestAudioFocus(held);
        if (result == AudioManager.AUDIOFOCUS_REQUEST_FAILED) {
            held = null;
        }

        setInterrupted(result != AudioManager.AUDIOFOCUS_REQUEST_GRANTED);
    }

    // The attributes name what the app plays, a call, media or the sound of a game, so the system treats the focus of the app as it treats those of other apps of the same kind.
    private AudioFocusRequest focusRequest(State state) {
        AudioAttributes.Builder attributes = new AudioAttributes.Builder();
        if (state.voice) {
            attributes.setUsage(AudioAttributes.USAGE_VOICE_COMMUNICATION);
            attributes.setContentType(AudioAttributes.CONTENT_TYPE_SPEECH);
        } else if (state.playback) {
            attributes.setUsage(AudioAttributes.USAGE_MEDIA);
            attributes.setContentType(AudioAttributes.CONTENT_TYPE_MUSIC);
        } else {
            attributes.setUsage(AudioAttributes.USAGE_GAME);
            attributes.setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION);
        }

        AudioFocusRequest.Builder focus = new AudioFocusRequest.Builder(AudioManager.AUDIOFOCUS_GAIN);
        focus.setAudioAttributes(attributes.build());
        focus.setAcceptsDelayedFocusGain(true);
        focus.setOnAudioFocusChangeListener(this);
        return focus.build();
    }

    // The mode of a call belongs to the app only while it sets it, so the session gives the normal mode back only for a mode that it set.
    private void setCommunication(boolean value) {
        if (communication == value) {
            return;
        }

        communication = value;
        manager.setMode(value ? AudioManager.MODE_IN_COMMUNICATION : AudioManager.MODE_NORMAL);
    }

    private void setInterrupted(boolean value) {
        if (interrupted != value) {
            interrupted = value;
            nativeInterruption(value);
        }
    }

    private static State state() {
        return HaylenProcess.get().audioSession();
    }

    private static native void nativeInterruption(boolean began);
}
