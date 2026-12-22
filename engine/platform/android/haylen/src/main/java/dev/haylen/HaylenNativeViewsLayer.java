package dev.haylen;

import android.view.View;
import android.view.ViewGroup;
import android.widget.FrameLayout;
import java.util.ArrayList;
import java.util.Comparator;
import java.util.List;

// The layer of the native views of one activity, which lies right over the surface of the app and under the views that plugins place over the app. It holds the host of every view and the overlay of every layer in the order of their layers, the host of a layer under its overlay and over everything of the layers below. A touch that lands on none of them reaches the surface, and screen readers reach each host only inside the element of its node.
final class HaylenNativeViewsLayer extends FrameLayout {
    private final HaylenActivity activity;
    private final List<HaylenNativeViewHost> hosts = new ArrayList<>();
    private final List<HaylenNativeOverlay> overlays = new ArrayList<>();
    private final List<View> ordered = new ArrayList<>();
    private final Comparator<View> byOrder = Comparator.comparingInt(this::orderOf);
    private float scale = 1.0F;

    HaylenNativeViewsLayer(HaylenActivity value) {
        super(value);
        activity = value;
        setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
        setClipChildren(true);
        View surface = value.surface();
        ViewGroup content = (ViewGroup) surface.getParent();
        content.addView(this, content.indexOfChild(surface) + 1, new FrameLayout.LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.MATCH_PARENT));
    }

    HaylenActivity getActivity() {
        return activity;
    }

    // The framebuffer pixels in a pixel of the window, below 1 while the app caps its pixel density.
    float getScale() {
        return scale;
    }

    void setScale(float value) {
        scale = value;
    }

    void addHost(HaylenNativeViewHost host) {
        hosts.add(host);
        addView(host);
    }

    void removeHost(HaylenNativeViewHost host) {
        hosts.remove(host);
        removeView(host);
    }

    void addOverlay(HaylenNativeOverlay overlay) {
        overlays.add(overlay);
        addView(overlay.getView());
    }

    void removeOverlay(HaylenNativeOverlay overlay) {
        overlays.remove(overlay);
        removeView(overlay.getView());
    }

    // Stacks the hosts and the overlays by their orders once a frame placed them, and moves nothing while they keep their places.
    void order() {
        ordered.clear();
        ordered.addAll(hosts);
        for (HaylenNativeOverlay overlay : overlays) {
            ordered.add(overlay.getView());
        }

        ordered.sort(byOrder);
        for (int index = 0; index < ordered.size(); ++index) {
            if (getChildAt(index) != ordered.get(index)) {
                for (View view : ordered) {
                    view.bringToFront();
                }

                return;
            }
        }
    }

    private int orderOf(View view) {
        if (view instanceof HaylenNativeViewHost host) {
            return host.getOrder();
        }

        for (HaylenNativeOverlay overlay : overlays) {
            if (overlay.getView() == view) {
                return overlay.getOrder();
            }
        }

        return 0;
    }

    // The hosts join the elements of their nodes in the tree of the surface instead, which `HaylenAccessibilityTree` hands to screen readers.
    @Override
    public void addChildrenForAccessibility(ArrayList<View> outChildren) {}
}
