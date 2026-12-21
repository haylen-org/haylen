package dev.haylen.plugin;

// Thrown by a handler or a screen to fail its call with a code that tells failures apart, such as `unsupported` or `denied`, and data for the app.
public final class HaylenFailure extends Exception {
    private static final long serialVersionUID = 1L;
    private final String code;
    private final transient Object data;

    public HaylenFailure(String message, String code, Object data) {
        super(message);
        this.code = code;
        this.data = data;
    }

    public String code() {
        return code;
    }

    public Object data() {
        return data;
    }
}
