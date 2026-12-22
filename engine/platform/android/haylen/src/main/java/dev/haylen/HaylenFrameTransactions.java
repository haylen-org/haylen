package dev.haylen;

import android.os.Build;
import android.view.AttachedSurfaceControl;
import android.view.SurfaceControl;
import android.view.SurfaceView;
import android.view.View;
import androidx.annotation.RequiresApi;
import java.util.function.Consumer;

// The transactions of the window through which the devices of Vulkan and OpenGL ES show the frames that move native views in the frame that moves them, from Android 14 on. Each such frame is a buffer of a child of the `SurfaceControl` of the surface of the app, which the frame thread sets in the transaction that `begin` starts and the main thread applies with the draw that moves the views, and the next frame of the surface hides the child again in the frame that it shows. The frame thread and the main thread both reach it, so its state stays under one lock.
final class HaylenFrameTransactions {
    private static final Object lock = new Object();
    private static SurfaceView surface;
    private static SurfaceControl parent;
    private static SurfaceControl child;
    private static SurfaceControl.Transaction pending;

    private HaylenFrameTransactions() {}

    // The activity hands over its surface as it starts and takes it back as it goes, which ends the child with it.
    static void attach(SurfaceView view) {
        synchronized (lock) {
            surface = view;
        }
    }

    static void detach(SurfaceView view) {
        synchronized (lock) {
            if (surface != view) {
                return;
            }

            surface = null;
            pending = null;
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.UPSIDE_DOWN_CAKE) {
                dropChild();
            }
        }
    }

    // Whether the window takes frames, which needs Android 14 and a surface of the activity that the system made.
    static boolean isAvailable() {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.UPSIDE_DOWN_CAKE) {
            return false;
        }

        synchronized (lock) {
            return surface != null && surface.getSurfaceControl() != null;
        }
    }

    // Starts the transaction of a frame, whose buffer has the size as the window shows it, the transform that turns it into the window, a data space and an opacity, and which the frame thread completes with the buffer. The surface stretches the buffer over itself, and a window without a surface takes no transaction.
    @RequiresApi(Build.VERSION_CODES.UPSIDE_DOWN_CAKE)
    static SurfaceControl.Transaction begin(int width, int height, int transform, int dataSpace, boolean opaque) {
        synchronized (lock) {
            SurfaceControl control = takeChild();
            if (control == null) {
                return null;
            }

            SurfaceControl.Transaction transaction = new SurfaceControl.Transaction();
            transaction.setLayer(control, 1);
            transaction.setPosition(control, 0.0f, 0.0f);
            transaction.setBufferTransform(control, transform);
            transaction.setScale(control, (float) surface.getWidth() / width, (float) surface.getHeight() / height);
            transaction.setDataSpace(control, dataSpace);
            transaction.setOpaque(control, opaque);
            transaction.setVisibility(control, true);
            pending = transaction;
            return transaction;
        }
    }

    // The child that the transaction of the frame shows the buffer on.
    static SurfaceControl child() {
        synchronized (lock) {
            return child;
        }
    }

    // Hides the child in the next frame of the surface, so the frame of the swapchain takes its place in the same frame.
    static void hide() {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.UPSIDE_DOWN_CAKE) {
            return;
        }

        synchronized (lock) {
            if (surface == null || child == null) {
                return;
            }

            SurfaceControl.Transaction transaction = new SurfaceControl.Transaction();
            transaction.setVisibility(child, false);
            surface.applyTransactionToFrame(transaction);
        }
    }

    // The transaction of the frame that ended, if it has one, which the main thread applies with the calls of the native views of that frame and the view that they lie in.
    static Consumer<View> take() {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.UPSIDE_DOWN_CAKE) {
            return null;
        }

        SurfaceControl.Transaction transaction;
        synchronized (lock) {
            transaction = pending;
            pending = null;
        }

        return transaction == null ? null : view -> apply(transaction, view);
    }

    // Applies the transaction with the next draw of the window of the view, which the view asks for, or at once while the view has no window.
    @RequiresApi(Build.VERSION_CODES.UPSIDE_DOWN_CAKE)
    private static void apply(SurfaceControl.Transaction transaction, View view) {
        AttachedSurfaceControl root = view == null ? null : view.getRootSurfaceControl();
        if (root == null || !root.applyTransactionOnDraw(transaction)) {
            transaction.apply();
            return;
        }

        view.invalidate();
    }

    // The child lies over the surface that the system made last, so a new surface makes it again.
    @RequiresApi(Build.VERSION_CODES.UPSIDE_DOWN_CAKE)
    private static SurfaceControl takeChild() {
        SurfaceControl current = surface == null ? null : surface.getSurfaceControl();
        if (current == null) {
            dropChild();
            return null;
        }

        if (current != parent || child == null) {
            dropChild();
            parent = current;
            child = new SurfaceControl.Builder().setName("haylen-frames").setParent(current).setHidden(true).build();
        }

        return child;
    }

    @RequiresApi(Build.VERSION_CODES.UPSIDE_DOWN_CAKE)
    private static void dropChild() {
        if (child != null) {
            SurfaceControl.Transaction transaction = new SurfaceControl.Transaction();
            transaction.reparent(child, null);
            transaction.apply();
            child.release();
        }

        child = null;
        parent = null;
    }
}
