package com.haylen.plugins.musiccar

import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.content.Intent
import android.content.pm.ServiceInfo
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.media.MediaMetadata
import android.media.browse.MediaBrowser
import android.media.session.MediaSession
import android.media.session.PlaybackState
import android.os.Bundle
import android.service.media.MediaBrowserService
import androidx.core.app.ServiceCompat
import dev.haylen.plugin.HaylenEngineHold
import org.json.JSONObject
import kotlin.math.roundToLong

// The media browser service of the app, which Android Auto binds to for the library and the media session of what plays, and which the app starts when it plays from the phone. It holds the engine while it runs, so Android Auto starts the app and its Lua without an activity, and it keeps the app in the foreground with the media notification while the app plays, so Android neither freezes nor ends the process in the background.
class MusicCarService : MediaBrowserService() {
    companion object {
        private const val NOTIFICATION = 0x4d434152
        private const val CHANNEL = "music-car"

        // The hints of the content style of Android Auto, which shows folders as a grid of their pictures and songs as a list (https://developer.android.com/training/cars/media#apply_content_style).
        private const val STYLE_SUPPORTED = "android.media.browse.CONTENT_STYLE_SUPPORTED"
        private const val STYLE_BROWSABLE = "android.media.browse.CONTENT_STYLE_BROWSABLE_HINT"
        private const val STYLE_PLAYABLE = "android.media.browse.CONTENT_STYLE_PLAYABLE_HINT"
        private const val STYLE_LIST = 1
        private const val STYLE_GRID = 2

        private const val ACTIONS = PlaybackState.ACTION_PLAY or PlaybackState.ACTION_PAUSE or PlaybackState.ACTION_PLAY_PAUSE or PlaybackState.ACTION_STOP or
            PlaybackState.ACTION_SKIP_TO_NEXT or PlaybackState.ACTION_SKIP_TO_PREVIOUS or PlaybackState.ACTION_SEEK_TO or PlaybackState.ACTION_PLAY_FROM_MEDIA_ID
    }

    private lateinit var session: MediaSession
    private var hold: HaylenEngineHold? = null
    private var notification: Notification? = null
    private var playing = false
    private var waiting = false
    private var foreground = false
    private var artworkBytes: ByteArray? = null
    private var artwork: Bitmap? = null

    override fun onCreate() {
        super.onCreate()
        session = MediaSession(this, "music-car")
        session.setCallback(MusicCarCommands())
        session.setPlaybackState(PlaybackState.Builder().setActions(ACTIONS).setState(PlaybackState.STATE_NONE, 0, 0.0f).build())
        sessionToken = session.sessionToken
        hold = MusicCarLibrary.context?.holdEngine("media")
        MusicCarLibrary.service = this
        MusicCarLibrary.track?.let(::show)
    }

    override fun onDestroy() {
        MusicCarLibrary.service = null
        session.release()
        hold?.release()
        super.onDestroy()
    }

    override fun onGetRoot(clientPackageName: String, clientUid: Int, rootHints: Bundle?): BrowserRoot {
        MusicCarArtwork.allow(this, clientPackageName)
        val extras = Bundle()
        extras.putBoolean(STYLE_SUPPORTED, true)
        extras.putInt(STYLE_BROWSABLE, STYLE_GRID)
        extras.putInt(STYLE_PLAYABLE, STYLE_LIST)
        return BrowserRoot(MusicCarLibrary.ROOT, extras)
    }

    override fun onLoadChildren(parentId: String, result: Result<List<MediaBrowser.MediaItem>>) {
        MusicCarLibrary.load(parentId, result)
    }

    // Android expects the notification of the service at once, also when the app paused in between, so the service shows it and leaves the foreground again.
    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        val shown = checkNotNull(notification) { "The service of the music started before it showed what plays." }
        ServiceCompat.startForeground(this, NOTIFICATION, shown, ServiceInfo.FOREGROUND_SERVICE_TYPE_MEDIA_PLAYBACK)
        foreground = true
        if (!playing && !waiting) {
            leaveForeground()
        }
        return START_NOT_STICKY
    }

    // Shows what plays, `{item, title, artist, album, duration, position, playing, waiting, artwork}` with the bytes of a PNG picture, in the media session and the media notification.
    fun show(track: JSONObject) {
        val picture = picture(track.opt("artwork") as? ByteArray)
        val metadata = MediaMetadata.Builder()
        metadata.putString(MediaMetadata.METADATA_KEY_MEDIA_ID, track.optString("item"))
        metadata.putString(MediaMetadata.METADATA_KEY_TITLE, track.optString("title"))
        metadata.putString(MediaMetadata.METADATA_KEY_ARTIST, track.optString("artist"))
        metadata.putString(MediaMetadata.METADATA_KEY_ALBUM, track.optString("album"))
        metadata.putLong(MediaMetadata.METADATA_KEY_DURATION, (track.optDouble("duration", 0.0) * 1000.0).roundToLong())
        if (picture != null) {
            metadata.putBitmap(MediaMetadata.METADATA_KEY_ALBUM_ART, picture)
            val bytes = checkNotNull(artworkBytes)
            metadata.putString(MediaMetadata.METADATA_KEY_ALBUM_ART_URI, MusicCarArtwork.publish(this, "playing/" + track.optString("item"), bytes).toString())
        }
        session.setMetadata(metadata.build())

        playing = track.optBoolean("playing")
        waiting = track.optBoolean("waiting")
        val position = (track.optDouble("position", 0.0) * 1000.0).roundToLong()
        val state = PlaybackState.Builder()
        state.setActions(ACTIONS)
        state.setState(if (playing) PlaybackState.STATE_PLAYING else PlaybackState.STATE_PAUSED, position, if (playing) 1.0f else 0.0f)
        session.setPlaybackState(state.build())
        session.isActive = true

        notification = notify(track, picture)
        follow()
    }

    // The service enters the foreground once the app plays and leaves it once the app pauses, which leaves the notification with the paused controls. A song that waits for the end of an interruption keeps it, since Android lets no app in the background enter the foreground again by itself.
    private fun follow() {
        if (playing && !foreground) {
            MusicCarLibrary.start()
        } else if (!playing && !waiting && foreground) {
            leaveForeground()
        }
    }

    private fun leaveForeground() {
        ServiceCompat.stopForeground(this, ServiceCompat.STOP_FOREGROUND_DETACH)
        foreground = false
    }

    // The notification opens the app when tapped, and shows the controls of the media session.
    private fun notify(track: JSONObject, picture: Bitmap?): Notification {
        val manager = getSystemService(NotificationManager::class.java)
        if (manager.getNotificationChannel(CHANNEL) == null) {
            val channel = NotificationChannel(CHANNEL, "Playback", NotificationManager.IMPORTANCE_LOW)
            channel.setShowBadge(false)
            manager.createNotificationChannel(channel)
        }

        val open = packageManager.getLaunchIntentForPackage(packageName)
        val builder = Notification.Builder(this, CHANNEL)
        builder.setSmallIcon(applicationInfo.icon)
        builder.setContentTitle(track.optString("title"))
        builder.setContentText(track.optString("artist"))
        builder.setVisibility(Notification.VISIBILITY_PUBLIC)
        builder.setOngoing(playing)
        builder.setStyle(Notification.MediaStyle().setMediaSession(session.sessionToken))
        if (open != null) {
            builder.setContentIntent(PendingIntent.getActivity(this, 0, open, PendingIntent.FLAG_IMMUTABLE or PendingIntent.FLAG_UPDATE_CURRENT))
        }
        if (picture != null) {
            builder.setLargeIcon(picture)
        }

        val shown = builder.build()
        manager.notify(NOTIFICATION, shown)
        return shown
    }

    // Keeps the picture of the bytes that it decoded last, so an update that only moves the position decodes nothing.
    private fun picture(bytes: ByteArray?): Bitmap? {
        if (bytes == null || bytes.isEmpty()) {
            return null
        }
        if (!bytes.contentEquals(artworkBytes)) {
            artworkBytes = bytes
            artwork = BitmapFactory.decodeByteArray(bytes, 0, bytes.size)
        }
        return artwork
    }
}
