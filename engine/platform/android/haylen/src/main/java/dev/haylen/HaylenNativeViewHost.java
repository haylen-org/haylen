package dev.haylen;

import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Outline;
import android.graphics.Path;
import android.graphics.RectF;
import android.os.Build;
import android.os.SystemClock;
import android.util.Log;
import android.view.FocusFinder;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.SurfaceView;
import android.view.TextureView;
import android.view.View;
import android.view.ViewGroup;
import android.view.ViewOutlineProvider;
import android.view.ViewParent;
import android.view.ViewTreeObserver;
import android.view.accessibility.AccessibilityNodeInfo;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.InputConnection;
import android.widget.FrameLayout;
import dev.haylen.plugin.HaylenFailure;
import dev.haylen.plugin.HaylenVideoStream;
import dev.haylen.plugin.HaylenView;
import java.util.ArrayList;
import org.json.JSONException;
import org.json.JSONObject;

// The host of one native view on the main thread. The host itself spans the part of the window that the clip of the node shows and clips to it, and its frame inside spans the node with the transform, the rounded corners and the view of the plugin, so the view follows its node in place, clip, opacity and transform. A view of the `texture` mode lies in the layer without showing, and the host draws it into a video stream of its plugin whenever it changes, with the input of the node dispatched to it.
final class HaylenNativeViewHost extends FrameLayout {
    private static final String TAG = "haylen";

    // The distance in points that a finger travels on a `cooperative` view before an area of the GUI around it takes it, the slop of the scroll areas of the UI.
    private static final float SLOP_POINTS = 12.0F;

    // Where the node of the view lies in one frame, in framebuffer pixels of the window, as `HaylenNativeViews.update` hands it.
    record Frame(float[] values, float[] regions, boolean visible, int order, boolean dragsHorizontally, boolean dragsVertically) {
        float x() {
            return values[0];
        }

        float y() {
            return values[1];
        }

        float width() {
            return values[2];
        }

        float height() {
            return values[3];
        }
    }

    // A call of the view of the plugin, which fails the view with what it throws.
    private interface Call {
        void run(HaylenView held) throws HaylenFailure;
    }

    // Who decides a touch that lands on a `cooperative` view: offered to the view until it takes the start of the touch, still open while the touch travels within the slop, the view, or the GUI once it dragged along an axis that the GUI moves.
    private enum Touch {
        NONE,
        OFFERED,
        DECIDING,
        NATIVE,
        GUI
    }

    private final HaylenRuntimeViewRequest request;
    private final HaylenNativeViewsLayer layer;
    private final FrameLayout frame;
    private final float[] radii = new float[4];
    private final ArrayList<View> focusables = new ArrayList<>();
    private final ViewTreeObserver.OnGlobalFocusChangeListener focusListener = this::focusChanged;
    private HaylenView view;
    private Frame placed;
    private int order;
    private Touch touch = Touch.NONE;
    private float touchStartX;
    private float touchStartY;
    private HaylenVideoStream stream;
    private Bitmap picture;
    private Canvas pictureCanvas;
    private boolean captureScheduled;
    private boolean shown;
    private final MotionEvents motion = new MotionEvents();

    HaylenNativeViewHost(HaylenRuntimeViewRequest value, HaylenNativeViewsLayer shownIn) {
        super(shownIn.getContext());
        request = value;
        layer = shownIn;
        frame = new FrameLayout(getContext());
        frame.setPivotX(0.0F);
        frame.setPivotY(0.0F);
        frame.setOutlineProvider(new Corners());
        frame.setClipToOutline(true);
        addView(frame, new LayoutParams(0, 0));
        setClipChildren(true);
        setVisibility(INVISIBLE);
        setAccessibilityDelegate(new Grafted());
    }

    int getOrder() {
        return order;
    }

    HaylenNativeViewsLayer getLayer() {
        return layer;
    }

    // Whether screen readers reach the view inside the element of its node, which a picture of a view never is.
    boolean isGrafted() {
        return request.mode().equals("layered") && isShown();
    }

    // Asks the factory of the plugin for the view, which shows once its first frame arrives.
    void start() {
        HaylenView.Factory factory = HaylenNativeViews.findFactory(request.plugin(), request.name());
        if (factory == null) {
            fail("The plugin \"" + request.plugin() + "\" added no native view named \"" + request.name() + "\" on this platform.", "notFound");
            return;
        }

        boolean streamed = request.mode().equals("stream");
        View shown = null;
        try {
            view = factory.make(request);
            shown = view == null || streamed ? null : view.view();
        } catch (Exception | LinkageError error) {
            failWith("could not be made", error);
            return;
        }

        if (view == null) {
            if (!request.hasFailed()) {
                fail("The factory of the native view \"" + request.name() + "\" of the plugin \"" + request.plugin() + "\" made no view and gave no reason.");
            }

            return;
        }

        if (streamed) {
            return;
        }

        if (shown == null) {
            fail("The native view \"" + request.name() + "\" of the plugin \"" + request.plugin() + "\" gives no view, which a view of the \"" + request.mode() + "\" mode needs.");
            return;
        }

        frame.addView(shown, new LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.MATCH_PARENT));
        layer.addHost(this);
        if (request.mode().equals("texture")) {
            setAlpha(0.0F);
            stream = HaylenRuntimeVideoStream.open(request.plugin(), "haylen-view-" + request.id(), new HaylenVideoStream.Options(HaylenVideoStream.Format.RGBA8));
            request.report(HaylenNativeViews.READY, 0, 0, "haylen-view-" + request.id(), null);
            return;
        }

        getViewTreeObserver().addOnGlobalFocusChangeListener(focusListener);
        request.report(HaylenNativeViews.READY, 0, 0, null, null);
    }

    void fail(String message) {
        fail(message, null);
    }

    void fail(String message, String code) {
        request.fail(message, code);
        release();
    }

    // Kotlin throws the checked exceptions of Java without declaring them, such as the `JSONException` of a parameter that is missing, so every exception of a plugin fails its view and none ends the app.
    private void failWith(String what, Throwable error) {
        String sentence = "The native view \"" + request.name() + "\" of the plugin \"" + request.plugin() + "\" " + what;
        Log.e(TAG, sentence + ".", error);
        fail(sentence + ": " + HaylenBridge.reason(error), error instanceof HaylenFailure failure ? failure.code() : null);
    }

    // A failure that the view gives itself reaches the node with its own sentence.
    private void call(String method, Call work) {
        try {
            work.run(view);
        } catch (HaylenFailure failure) {
            fail(failure.getMessage(), failure.code());
        } catch (Exception | LinkageError error) {
            failWith("failed in \"" + method + "\"", error);
        }
    }

    private boolean takesFocus(String entry) {
        try {
            return view.focus(entry);
        } catch (Exception | LinkageError error) {
            failWith("failed in \"focus\"", error);
            return true;
        }
    }

    // A view of the `stream` mode shows only as the picture that its node draws, so it takes no place and hears only whether it shows.
    void place(Frame value) {
        placed = value;
        order = value.order() * 2;
        if (view == null) {
            return;
        }

        if (frame.getChildCount() > 0) {
            placeView(value);
        }

        if (shown != value.visible()) {
            shown = value.visible();
            call("setVisible", held -> held.setVisible(shown));
        }
    }

    // Places the view where its node lies in this frame, after the transform of the node, which turns and scales the frame about its origin.
    private void placeView(Frame value) {
        float scale = layer.getScale();
        float[] values = value.values();
        boolean texture = request.mode().equals("texture");
        if (texture) {
            setLayoutParams(placedAt(0, 0, value.width() / scale, value.height() / scale));
            frame.setLayoutParams(new LayoutParams(Math.round(value.width() / scale), Math.round(value.height() / scale)));
        } else {
            setLayoutParams(placedAt(values[10] / scale, values[11] / scale, values[12] / scale, values[13] / scale));
            setAlpha(values[18]);
            frame.setLayoutParams(new LayoutParams(Math.round(value.width() / scale), Math.round(value.height() / scale)));
            transformFrame(values, scale);
            System.arraycopy(values, 14, radii, 0, 4);
            for (int corner = 0; corner < 4; ++corner) {
                radii[corner] /= scale;
            }

            frame.invalidateOutline();
        }

        // A view of the `texture` mode stays visible without showing, since Android draws no view that hides, so its picture keeps up with it.
        int visibility = value.visible() || texture ? VISIBLE : INVISIBLE;
        if (getVisibility() != visibility) {
            setVisibility(visibility);
            tellTree();
        }
    }

    // The tree of the surface holds the view only while it shows, which changes without a change of an element.
    private void tellTree() {
        HaylenAccessibilityTree tree = layer.accessibilityTree();
        if (tree != null) {
            tree.updateView(request.id());
        }
    }

    // The linear part of the transform is a turn after a scale along each axis, since the GUI turns and scales its nodes, and its translation moves the origin of the node.
    private void transformFrame(float[] values, float scale) {
        float a = values[4];
        float b = values[5];
        float c = values[6];
        float d = values[7];
        float scaleX = (float) Math.hypot(a, b);
        float scaleY = scaleX == 0.0F ? 0.0F : (a * d - b * c) / scaleX;
        float originX = a * values[0] + c * values[1] + values[8];
        float originY = b * values[0] + d * values[1] + values[9];
        frame.setRotation((float) Math.toDegrees(Math.atan2(b, a)));
        frame.setScaleX(scaleX);
        frame.setScaleY(scaleY);
        frame.setTranslationX((originX - values[10]) / scale);
        frame.setTranslationY((originY - values[11]) / scale);
    }

    private static LayoutParams placedAt(float left, float top, float width, float height) {
        LayoutParams params = new LayoutParams(Math.round(width), Math.round(height));
        params.leftMargin = Math.round(left);
        params.topMargin = Math.round(top);
        return params;
    }

    void setParams(String json) {
        if (view != null) {
            JSONObject params = parse(json);
            call("setParams", held -> held.setParams(params));
        }
    }

    // The node hands a view of the `stream` mode its input, and the host dispatches the input of a view of the `texture` mode to the view as the touches and keys of Android.
    void pointer(String json) {
        if (view == null) {
            return;
        }

        JSONObject event = parse(json);
        if (request.mode().equals("stream")) {
            call("pointer", held -> held.pointer(event));
            return;
        }

        float scale = layer.getScale();
        motion.dispatch(frame, event, scale);
    }

    void key(String json) {
        if (view == null) {
            return;
        }

        JSONObject event = parse(json);
        if (request.mode().equals("stream")) {
            call("key", held -> held.key(event));
            return;
        }

        int code = event.optInt("code", KeyEvent.KEYCODE_UNKNOWN);
        KeyEvent key = new KeyEvent(SystemClock.uptimeMillis(), SystemClock.uptimeMillis(), event.optBoolean("down") ? KeyEvent.ACTION_DOWN : KeyEvent.ACTION_UP, code, event.optBoolean("repeat") ? 1 : 0, event.optInt("meta"));
        boolean types = key.isPrintingKey() || (code == KeyEvent.KEYCODE_SPACE && isEditor(frame.findFocus()));
        if (!types) {
            frame.dispatchKeyEvent(key);
        }
    }

    private static boolean isEditor(View focused) {
        return focused != null && focused.onCheckIsTextEditor();
    }

    // A key that types a character arrives as its text, which goes to the editor that holds the focus in the view. The space bar types only there, and presses any other control as a key.
    void typed(String text) {
        if (view == null) {
            return;
        }

        if (request.mode().equals("stream")) {
            call("text", held -> held.text(text));
            return;
        }

        View focused = frame.findFocus();
        if (!isEditor(focused)) {
            return;
        }

        InputConnection connection = focused.onCreateInputConnection(new EditorInfo());
        if (connection != null) {
            connection.commitText(text, 1);
        }
    }

    void focus(boolean last) {
        if (view == null || frame.getChildCount() == 0 || takesFocus(last ? "last" : "first")) {
            return;
        }

        focusables.clear();
        frame.addFocusables(focusables, View.FOCUS_FORWARD);
        if (!focusables.isEmpty()) {
            focusables.get(last ? focusables.size() - 1 : 0).requestFocus();
        }
    }

    // The surface of the app takes the keyboard back, after the editor of the view lets it go, since the surface leaves the focus to an editor that holds it.
    void blur() {
        View focused = frame.findFocus();
        if (focused == null) {
            return;
        }

        focused.clearFocus();
        layer.surface().requestFocus();
    }

    void release() {
        request.end();
        HaylenNativeViews.forget(request.id());
        getViewTreeObserver().removeOnGlobalFocusChangeListener(focusListener);
        if (getParent() == layer) {
            layer.removeHost(this);
            tellTree();
        }

        if (view != null) {
            HaylenView ended = view;
            view = null;
            try {
                ended.release();
            } catch (Exception | LinkageError error) {
                Log.e(TAG, "The native view \"" + request.name() + "\" of the plugin \"" + request.plugin() + "\" failed in \"release\".", error);
            }
        }
    }

    // Tab and the directions that leave the last or the first control of the view hand the focus back to the GUI, which moves it on from the node.
    @Override
    public View focusSearch(View focused, int direction) {
        View next = FocusFinder.getInstance().findNextFocus(frame, focused, direction);
        if (next != null) {
            return next;
        }

        boolean forward = direction == FOCUS_FORWARD || direction == FOCUS_DOWN || direction == FOCUS_RIGHT;
        request.report(forward ? HaylenNativeViews.FOCUS_NEXT : HaylenNativeViews.FOCUS_PREVIOUS, 0, 0, null, null);
        return layer.surface();
    }

    // A finger outside the view takes the focus from it and gives it to no other, and Android would then keep the first arrow for itself to find a focus, so the surface takes it and the app hears that arrow.
    private void focusChanged(View oldFocus, View newFocus) {
        boolean had = oldFocus != null && contains(oldFocus);
        boolean has = newFocus != null && contains(newFocus);
        if (has && !had) {
            request.report(HaylenNativeViews.FOCUSED, 0, 0, null, null);
        } else if (had && !has) {
            request.report(HaylenNativeViews.BLURRED, 0, 0, null, null);
            if (newFocus == null) {
                layer.surface().requestFocus();
            }
        }
    }

    private boolean contains(View descendant) {
        if (descendant == this) {
            return true;
        }

        for (ViewParent parent = descendant.getParent(); parent != null; parent = parent.getParent()) {
            if (parent == this) {
                return true;
            }
        }

        return false;
    }

    // A touch over a part that the GUI covers, or over a view that takes no pointer, reaches the surface under the layer. A `cooperative` view shares the touch with the GUI until the touch shows where it goes: the GUI takes a drag past the slop along an axis that it moves, and the view takes everything else, so the GUI hears the end of the touch as a cancel.
    @Override
    public boolean dispatchTouchEvent(MotionEvent event) {
        if (request.mode().equals("texture") || request.interaction().equals("none")) {
            return false;
        }

        if (event.getActionMasked() == MotionEvent.ACTION_DOWN) {
            if (isCovered(event)) {
                touch = Touch.NONE;
                return false;
            }

            touchStartX = event.getX();
            touchStartY = event.getY();
            touch = request.interaction().equals("cooperative") && placed != null && (placed.dragsHorizontally() || placed.dragsVertically()) ? Touch.OFFERED : Touch.NATIVE;
        }

        if (touch == Touch.OFFERED) {
            return offer(event);
        }

        if (touch == Touch.NONE) {
            return false;
        }

        if (touch == Touch.DECIDING) {
            decide(event);
            if (touch == Touch.GUI) {
                return true;
            }
        } else if (touch == Touch.GUI) {
            forward(event, event.getActionMasked());
            return true;
        }

        return super.dispatchTouchEvent(event);
    }

    // A view that takes the start of a touch shares it with the GUI, and one that leaves it hands the whole touch to the surface under the layer, which Android then gives the start itself.
    private boolean offer(MotionEvent event) {
        if (!super.dispatchTouchEvent(event)) {
            touch = Touch.NONE;
            return false;
        }

        if (touch == Touch.OFFERED) {
            forward(event, event.getActionMasked());
            touch = Touch.DECIDING;
        }

        return true;
    }

    private void decide(MotionEvent event) {
        float slop = SLOP_POINTS * getResources().getDisplayMetrics().density;
        float travelX = Math.abs(event.getX() - touchStartX);
        float travelY = Math.abs(event.getY() - touchStartY);
        int action = event.getActionMasked();
        if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL) {
            forward(event, MotionEvent.ACTION_CANCEL);
            touch = Touch.NATIVE;
            return;
        }

        if (Math.max(travelX, travelY) < slop) {
            forward(event, action);
            return;
        }

        boolean alongGui = travelX > travelY ? placed.dragsHorizontally() : placed.dragsVertically();
        if (!alongGui) {
            forward(event, MotionEvent.ACTION_CANCEL);
            touch = Touch.NATIVE;
            return;
        }

        forward(event, action);
        MotionEvent cancel = MotionEvent.obtain(event);
        cancel.setAction(MotionEvent.ACTION_CANCEL);
        super.dispatchTouchEvent(cancel);
        cancel.recycle();
        touch = Touch.GUI;
    }

    // A view that keeps its touches, such as a map that pans, decides the touch for itself.
    @Override
    public void requestDisallowInterceptTouchEvent(boolean disallow) {
        super.requestDisallowInterceptTouchEvent(disallow);
        if (disallow && touch == Touch.OFFERED) {
            touch = Touch.NATIVE;
        } else if (disallow && touch == Touch.DECIDING) {
            MotionEvent cancel = MotionEvent.obtain(SystemClock.uptimeMillis(), SystemClock.uptimeMillis(), MotionEvent.ACTION_CANCEL, touchStartX, touchStartY, 0);
            forward(cancel, MotionEvent.ACTION_CANCEL);
            cancel.recycle();
            touch = Touch.NATIVE;
        }
    }

    // Hands the touch to the surface of the app in the coordinates of the layer, which lies right over the surface.
    private void forward(MotionEvent event, int action) {
        MotionEvent copy = MotionEvent.obtain(event);
        if (action == MotionEvent.ACTION_CANCEL) {
            copy.setAction(MotionEvent.ACTION_CANCEL);
        }

        copy.offsetLocation(getLeft(), getTop());
        layer.surface().dispatchTouchEvent(copy);
        copy.recycle();
    }

    private boolean isCovered(MotionEvent event) {
        if (placed == null) {
            return false;
        }

        float scale = layer.getScale();
        float x = (getLeft() + event.getX()) * scale;
        float y = (getTop() + event.getY()) * scale;
        float[] regions = placed.regions();
        for (int index = 0; index + 3 < regions.length; index += 4) {
            if (x >= regions[index] && x < regions[index] + regions[index + 2] && y >= regions[index + 1] && y < regions[index + 1] + regions[index + 3]) {
                return true;
            }
        }

        return false;
    }

    // A view of the `texture` mode draws again whenever anything inside it changes, once per frame of the display.
    @Override
    public void onDescendantInvalidated(View child, View target) {
        super.onDescendantInvalidated(child, target);
        if (stream != null && !captureScheduled) {
            captureScheduled = true;
            postOnAnimation(this::capture);
        }
    }

    private void capture() {
        captureScheduled = false;
        if (stream == null || view == null) {
            return;
        }

        if (holdsSurfaces(frame)) {
            fail("The native view \"" + request.name() + "\" of the plugin \"" + request.plugin() + "\" holds a \"SurfaceView\" or a \"TextureView\", whose pictures Android draws apart from the views, so it shows only in the \"layered\" mode.");
            return;
        }

        int width = frame.getWidth();
        int height = frame.getHeight();
        if (width <= 0 || height <= 0) {
            return;
        }

        if (picture == null || picture.getWidth() != width || picture.getHeight() != height) {
            picture = Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888);
            pictureCanvas = new Canvas(picture);
        }

        picture.eraseColor(0);
        frame.draw(pictureCanvas);
        stream.push(picture, SystemClock.uptimeMillis() / 1000.0);
    }

    private static boolean holdsSurfaces(View root) {
        if (root instanceof SurfaceView || root instanceof TextureView) {
            return true;
        }

        if (root instanceof ViewGroup group) {
            for (int index = 0; index < group.getChildCount(); ++index) {
                if (holdsSurfaces(group.getChildAt(index))) {
                    return true;
                }
            }
        }

        return false;
    }

    private static JSONObject parse(String json) {
        try {
            return new JSONObject(json);
        } catch (JSONException error) {
            throw new IllegalArgumentException("The engine handed a native view a value that is no JSON object.", error);
        }
    }

    // The rounded corners of the node, from the top left clockwise. Android 13 and later clip to a path, while older versions clip only to a rectangle whose corners share one radius, so they round every corner with the smallest radius of the node.
    private final class Corners extends ViewOutlineProvider {
        private final Path path = new Path();
        private final RectF bounds = new RectF();
        private final float[] pathRadii = new float[8];

        @Override
        public void getOutline(View target, Outline outline) {
            int width = target.getWidth();
            int height = target.getHeight();
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
                for (int corner = 0; corner < 4; ++corner) {
                    pathRadii[corner * 2] = radii[corner];
                    pathRadii[corner * 2 + 1] = radii[corner];
                }

                bounds.set(0, 0, width, height);
                path.reset();
                path.addRoundRect(bounds, pathRadii, Path.Direction.CW);
                outline.setPath(path);
                return;
            }

            float smallest = Math.min(Math.min(radii[0], radii[1]), Math.min(radii[2], radii[3]));
            outline.setRoundRect(0, 0, width, height, smallest);
        }
    }

    // Screen readers reach the view inside the element of its node, which the tree of the surface describes.
    private final class Grafted extends View.AccessibilityDelegate {
        @Override
        public void onInitializeAccessibilityNodeInfo(View host, AccessibilityNodeInfo info) {
            super.onInitializeAccessibilityNodeInfo(host, info);
            HaylenAccessibilityTree tree = layer.accessibilityTree();
            Integer element = tree == null ? null : tree.findVirtualIdOfView(request.id());
            if (element != null) {
                info.setParent(layer.surface(), element);
            }
        }
    }

    // The touches of the node over the picture of a view of the `texture` mode, which the host dispatches as the motion events of Android with every finger that is down.
    private static final class MotionEvents {
        private final ArrayList<Long> ids = new ArrayList<>();
        // The pointer id of each finger, the lowest one free as it comes down, which it keeps until it lifts, as the fingers of Android do.
        private final ArrayList<Integer> pointers = new ArrayList<>();
        private final ArrayList<float[]> positions = new ArrayList<>();
        private long downTime;

        void dispatch(ViewGroup target, JSONObject event, float scale) {
            String kind = event.optString("kind");
            long id = event.optLong("id");
            float x = (float) event.optDouble("x") / scale;
            float y = (float) event.optDouble("y") / scale;
            long now = SystemClock.uptimeMillis();
            if (kind.equals("wheel")) {
                scroll(target, event, x, y, now);
                return;
            }

            int index = ids.indexOf(id);
            if (kind.equals("down")) {
                if (ids.isEmpty()) {
                    downTime = now;
                }

                int pointer = 0;
                while (pointers.contains(pointer)) {
                    ++pointer;
                }

                ids.add(id);
                pointers.add(pointer);
                positions.add(new float[] {x, y});
                index = ids.size() - 1;
                send(target, ids.size() == 1 ? MotionEvent.ACTION_DOWN : MotionEvent.ACTION_POINTER_DOWN, index, now);
                return;
            }

            if (index < 0) {
                return;
            }

            positions.get(index)[0] = x;
            positions.get(index)[1] = y;
            switch (kind) {
                case "move" -> send(target, MotionEvent.ACTION_MOVE, index, now);
                case "up" -> {
                    send(target, ids.size() == 1 ? MotionEvent.ACTION_UP : MotionEvent.ACTION_POINTER_UP, index, now);
                    ids.remove(index);
                    pointers.remove(index);
                    positions.remove(index);
                }
                case "cancel" -> {
                    send(target, MotionEvent.ACTION_CANCEL, index, now);
                    ids.clear();
                    pointers.clear();
                    positions.clear();
                }
                default -> {}
            }
        }

        private void send(ViewGroup target, int action, int index, long now) {
            int count = ids.size();
            MotionEvent.PointerProperties[] properties = new MotionEvent.PointerProperties[count];
            MotionEvent.PointerCoords[] coords = new MotionEvent.PointerCoords[count];
            for (int pointer = 0; pointer < count; ++pointer) {
                properties[pointer] = new MotionEvent.PointerProperties();
                properties[pointer].id = pointers.get(pointer);
                properties[pointer].toolType = MotionEvent.TOOL_TYPE_FINGER;
                coords[pointer] = new MotionEvent.PointerCoords();
                coords[pointer].x = positions.get(pointer)[0];
                coords[pointer].y = positions.get(pointer)[1];
                coords[pointer].pressure = 1.0F;
                coords[pointer].size = 1.0F;
            }

            int masked = action == MotionEvent.ACTION_POINTER_DOWN || action == MotionEvent.ACTION_POINTER_UP ? action | (index << MotionEvent.ACTION_POINTER_INDEX_SHIFT) : action;
            MotionEvent event = MotionEvent.obtain(downTime, now, masked, count, properties, coords, 0, 0, 1.0F, 1.0F, 0, 0, InputDevice.SOURCE_TOUCHSCREEN, 0);
            target.dispatchTouchEvent(event);
            event.recycle();
        }

        private static void scroll(ViewGroup target, JSONObject event, float x, float y, long now) {
            MotionEvent.PointerProperties[] properties = {new MotionEvent.PointerProperties()};
            properties[0].toolType = MotionEvent.TOOL_TYPE_MOUSE;
            MotionEvent.PointerCoords[] coords = {new MotionEvent.PointerCoords()};
            coords[0].x = x;
            coords[0].y = y;
            coords[0].setAxisValue(MotionEvent.AXIS_HSCROLL, (float) event.optDouble("scrollX"));
            coords[0].setAxisValue(MotionEvent.AXIS_VSCROLL, (float) event.optDouble("scrollY"));
            MotionEvent scrolled = MotionEvent.obtain(now, now, MotionEvent.ACTION_SCROLL, 1, properties, coords, 0, 0, 1.0F, 1.0F, 0, 0, InputDevice.SOURCE_MOUSE, 0);
            target.dispatchGenericMotionEvent(scrolled);
            scrolled.recycle();
        }
    }
}
