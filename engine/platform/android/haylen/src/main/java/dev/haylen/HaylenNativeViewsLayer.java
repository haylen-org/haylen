package dev.haylen;

import android.content.Context;
import android.view.View;
import android.view.ViewGroup;
import android.widget.FrameLayout;
import java.util.ArrayList;
import java.util.Comparator;
import java.util.List;

// The layer of the native views of one window, the activity or the presentation of an output, which lies right over the surface of the app in that window and under the views that plugins place over the app. It holds the host of every view and the overlay of every layer in the order of their layers, the host of a layer under its overlay and over everything of the layers below. A touch that lands on none of them reaches the surface, and screen readers reach each host only inside the element of its node.
final class HaylenNativeViewsLayer extends FrameLayout {
    private final HaylenActivity activity;
    private final View surface;
    private final HaylenAccessibilityTree outputTree;
    private final List<HaylenNativeViewHost> hosts = new ArrayList<>();
    private final List<HaylenNativeOverlay> overlays = new ArrayList<>();
    private final List<View> ordered = new ArrayList<>();
    private final Comparator<View> byOrder = Comparator.comparingInt(this::orderOf);
    private float scale = 1.0F;

    HaylenNativeViewsLayer(HaylenActivity value) {
        this(value, value, value.surface(), null);
    }

    // The layer of the presentation of an output, whose render target takes every pixel of its surface.
    HaylenNativeViewsLayer(View outputSurface, HaylenAccessibilityTree tree) {
        this(outputSurface.getContext(), null, outputSurface, tree);
    }

    private HaylenNativeViewsLayer(Context context, HaylenActivity owner, View shown, HaylenAccessibilityTree tree) {
        super(context);
        activity = owner;
        surface = shown;
        outputTree = tree;
        setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
        setClipChildren(true);
        ViewGroup content = (ViewGroup) shown.getParent();
        content.addView(this, content.indexOfChild(shown) + 1, new FrameLayout.LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.MATCH_PARENT));
    }

    // The activity of the layer of the window of the app, or null for the layer of an output.
    HaylenActivity getActivity() {
        return activity;
    }

    // The surface that the GPU device draws the GUIs into, which takes the touches and the focus that the views give back.
    View surface() {
        return surface;
    }

    // The tree of the elements of the GUIs in the window of the layer, which holds the element of the node of each view.
    HaylenAccessibilityTree accessibilityTree() {
        return activity != null ? activity.accessibilityTree() : outputTree;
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
