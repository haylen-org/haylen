package com.haylen.app.uitests

import android.content.ComponentName
import android.content.Context
import android.graphics.BitmapFactory
import android.media.MediaMetadata
import android.media.browse.MediaBrowser
import android.media.session.MediaController
import android.media.session.PlaybackState
import androidx.test.uiautomator.By
import java.util.concurrent.LinkedBlockingQueue
import java.util.concurrent.TimeUnit
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test

// The media service of the Music Car plugin, which the test binds through a media browser, the way Android Auto and Android Automotive OS bind it: the app runs without an activity, lists the tabs of its library, the newest albums with their covers and the songs of an album, plays a song of the album from that list, pauses, plays and skips through its media session, and the song plays to its end in the background and the next one follows it.
class MediaBrowserTests : HaylenUiTestCase() {
    companion object {
        const val SERVICE = "com.haylen.plugins.musiccar.MusicCarService"
        val TABS = listOf("Playlists", "Albums", "Artists", "Genres")
        const val ALBUM_COUNT = 60
        // The longest song of the library lasts less than a minute and a half, so the next song follows within that time.
        const val SONG_TIMEOUT = 120_000L
    }

    override val startsApp = false

    @Test
    fun theCarBrowsesAndPlaysTheLibraryWithoutAnActivity() {
        val car = Car(instrumentation.context)
        try {
            car.connect(identifier)
            val tabs = car.children(car.root)
            assertEquals("The car must list the tabs of the library.", TABS, tabs.map { it.description.title.toString() })

            val albums = car.children(tabs[1].mediaId!!)
            assertEquals("The car must list the newest albums.", ALBUM_COUNT, albums.size)
            assertTrue("Every album must open the list of its songs.", albums.all { it.isBrowsable })
            assertTrue("The car must show the cover of an album.", isPicture(albums[0]))

            val songs = car.children(albums[0].mediaId!!)
            assertTrue("The album must list its songs, which play. It lists ${songs.size}.", songs.size >= 5 && songs.all { it.isPlayable })
            val controller = car.controller()
            controller.transportControls.playFromMediaId(songs[2].mediaId, null)
            expectSong(controller, songs[2], PlaybackState.STATE_PLAYING)

            controller.transportControls.pause()
            expectSong(controller, songs[2], PlaybackState.STATE_PAUSED)
            controller.transportControls.play()
            expectSong(controller, songs[2], PlaybackState.STATE_PLAYING)
            controller.transportControls.skipToNext()
            expectSong(controller, songs[3], PlaybackState.STATE_PLAYING)

            expectSong(controller, songs[4], PlaybackState.STATE_PLAYING, SONG_TIMEOUT)
            assertNull("The app must play without an activity.", device.findObject(By.pkg(identifier).depth(0)))
            controller.transportControls.pause()
        } finally {
            car.close()
        }
    }

    // Waits until the media session plays the song in the state, and the song shows its title and its cover.
    private fun expectSong(controller: MediaController, song: MediaBrowser.MediaItem, state: Int, timeout: Long = TIMEOUT) {
        val title = song.description.title.toString()
        waitUntil("The car must show \"$title\" in the state $state. It shows \"${controller.metadata?.getString(MediaMetadata.METADATA_KEY_TITLE)}\" in the state ${controller.playbackState?.state}.", timeout) {
            controller.metadata?.getString(MediaMetadata.METADATA_KEY_TITLE) == title && controller.playbackState?.state == state
        }
        assertNotNull("The car must show the cover of \"$title\".", controller.metadata?.getBitmap(MediaMetadata.METADATA_KEY_ALBUM_ART))
    }

    // The car reads the cover of an item from the content URI that the app gives it.
    private fun isPicture(item: MediaBrowser.MediaItem): Boolean {
        val uri = item.description.iconUri ?: return false
        val stream = instrumentation.context.contentResolver.openInputStream(uri) ?: return false
        val picture = stream.use { BitmapFactory.decodeStream(it) }
        return picture != null && picture.width > 0
    }

    // The media browser that the car connects to the service of the app with, whose callbacks arrive on the main thread.
    private inner class Car(private val context: Context) {
        private val connected = LinkedBlockingQueue<Boolean>()
        private var browser: MediaBrowser? = null

        val root: String
            get() = browser!!.root

        fun connect(app: String) {
            val callback = object : MediaBrowser.ConnectionCallback() {
                override fun onConnected() {
                    connected.add(true)
                }

                override fun onConnectionFailed() {
                    connected.add(false)
                }
            }
            instrumentation.runOnMainSync {
                browser = MediaBrowser(context, ComponentName(app, SERVICE), callback, null).also { it.connect() }
            }
            assertEquals("The media service of the app does not connect.", true, connected.poll(TIMEOUT, TimeUnit.MILLISECONDS))
        }

        fun children(parent: String): List<MediaBrowser.MediaItem> {
            val loaded = LinkedBlockingQueue<List<MediaBrowser.MediaItem>>()
            val callback = object : MediaBrowser.SubscriptionCallback() {
                override fun onChildrenLoaded(parentId: String, children: List<MediaBrowser.MediaItem>) {
                    loaded.add(children)
                }

                override fun onError(parentId: String) {
                    loaded.add(emptyList())
                }
            }
            instrumentation.runOnMainSync { browser!!.subscribe(parent, callback) }
            val children = loaded.poll(TIMEOUT, TimeUnit.MILLISECONDS)
            instrumentation.runOnMainSync { browser!!.unsubscribe(parent, callback) }
            assertNotNull("The app does not list the items of \"$parent\".", children)
            return children!!
        }

        fun controller(): MediaController = MediaController(context, browser!!.sessionToken)

        fun close() {
            instrumentation.runOnMainSync { browser?.disconnect() }
        }
    }
}
