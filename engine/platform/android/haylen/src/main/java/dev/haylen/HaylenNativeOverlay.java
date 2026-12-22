package dev.haylen;

import android.graphics.SurfaceTexture;
import android.view.Surface;
import android.view.TextureView;
import android.view.View;
import android.widget.FrameLayout;

// One overlay of the native views, a transparent `TextureView` right over the view of its layer, which shows the frames that the GPU device of the app draws into the surface of its texture. The overlay owns the texture, so the view never destroys it while it moves between layouts.
final class HaylenNativeOverlay {
    private final SurfaceTexture texture;
    private final Surface surface;
    private final int output;
    private HaylenNativeViewsLayer layer;
    private TextureView view;
    private int order;

    HaylenNativeOverlay(SurfaceTexture texture, Surface surface, int shownOn) {
        this.texture = texture;
        this.surface = surface;
        output = shownOn;
    }

    // The output whose window shows the overlay, or 0 for the window of the app.
    int getOutput() {
        return output;
    }

    int getOrder() {
        return order;
    }

    TextureView getView() {
        return view;
    }

    void attach(HaylenNativeViewsLayer value) {
        if (value == null) {
            return;
        }

        layer = value;
        view = new TextureView(layer.getContext());
        view.setOpaque(false);
        view.setSurfaceTextureListener(new Listener());
        view.setSurfaceTexture(texture);
        view.setVisibility(View.GONE);
        view.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_NO);
        layer.addOverlay(this);
    }

    void detach() {
        layer = null;
        view = null;
    }

    // Places the overlay over the part of the window that it covers in framebuffer pixels, with the order of the overlay of its layer among the views. The engine sizes the buffers of its surface itself on the frame thread.
    void place(int left, int top, int width, int height, int layerOrder, boolean visible) {
        order = layerOrder * 2 + 1;
        if (view == null) {
            return;
        }

        float scale = layer.getScale();
        FrameLayout.LayoutParams params = new FrameLayout.LayoutParams(Math.round(width / scale), Math.round(height / scale));
        params.leftMargin = Math.round(left / scale);
        params.topMargin = Math.round(top / scale);
        view.setLayoutParams(params);
        view.setVisibility(visible ? View.VISIBLE : View.GONE);
    }

    // The engine lets go of the overlay once its GPU device let go of the surface, so the texture ends with it.
    void release() {
        if (view != null) {
            layer.removeOverlay(this);
        }

        surface.release();
        texture.release();
    }

    // The view hands the texture back instead of destroying it, since the overlay owns it.
    private static final class Listener implements TextureView.SurfaceTextureListener {
        @Override
        public void onSurfaceTextureAvailable(SurfaceTexture surface, int width, int height) {}

        @Override
        public void onSurfaceTextureSizeChanged(SurfaceTexture surface, int width, int height) {}

        @Override
        public boolean onSurfaceTextureDestroyed(SurfaceTexture surface) {
            return false;
        }

        @Override
        public void onSurfaceTextureUpdated(SurfaceTexture surface) {}
    }
}
