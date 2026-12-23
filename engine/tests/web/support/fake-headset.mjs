// The WebGL layer of a session: a framebuffer of the context of the app that holds both eyes side by side. It leaves the bindings of the app as they were.
class FakeHeadsetLayer {
    static kEyeSize = 256;

    constructor(session, context) {
        const size = FakeHeadsetLayer.kEyeSize;
        const boundTexture = context.getParameter(context.TEXTURE_BINDING_2D);
        const boundFramebuffer = context.getParameter(context.DRAW_FRAMEBUFFER_BINDING);
        const texture = context.createTexture();
        context.bindTexture(context.TEXTURE_2D, texture);
        context.texStorage2D(context.TEXTURE_2D, 1, context.RGBA8, size * 2, size);
        this.context = context;
        this.framebuffer = context.createFramebuffer();
        this.framebufferWidth = size * 2;
        this.framebufferHeight = size;
        context.bindFramebuffer(context.DRAW_FRAMEBUFFER, this.framebuffer);
        context.framebufferTexture2D(context.DRAW_FRAMEBUFFER, context.COLOR_ATTACHMENT0, context.TEXTURE_2D, texture, 0);
        context.bindTexture(context.TEXTURE_2D, boundTexture);
        context.bindFramebuffer(context.DRAW_FRAMEBUFFER, boundFramebuffer);
    }

    getViewport(view) {
        const size = FakeHeadsetLayer.kEyeSize;
        return { x: view.eye === "left" ? 0 : size, y: 0, width: size, height: size };
    }

    // The color in the middle of the left eye and of the right eye.
    readMiddles() {
        const context = this.context;
        const boundFramebuffer = context.getParameter(context.READ_FRAMEBUFFER_BINDING);
        const boundBuffer = context.getParameter(context.PIXEL_PACK_BUFFER_BINDING);
        context.bindFramebuffer(context.READ_FRAMEBUFFER, this.framebuffer);
        context.bindBuffer(context.PIXEL_PACK_BUFFER, null);
        const half = FakeHeadsetLayer.kEyeSize / 2;
        const middles = [half, half * 3].map((x) => {
            const pixel = new Uint8Array(4);
            context.readPixels(x, half, 1, 1, context.RGBA, context.UNSIGNED_BYTE, pixel);
            return [...pixel];
        });
        context.bindFramebuffer(context.READ_FRAMEBUFFER, boundFramebuffer);
        context.bindBuffer(context.PIXEL_PACK_BUFFER, boundBuffer);
        return middles;
    }
}

// A headset of WebXR with a right controller, which a page takes in place of the WebXR of its browser and which a check moves, presses, hides and takes off as `haylenHeadset`.
export class FakeHeadset {
    static kEyeOffset = 0.032;
    static kFeatures = ["viewer", "local", "local-floor"];

    constructor() {
        this.head = { x: 0.5, y: 1.6, z: 0.3 };
        this.asked = null;
        this.session = null;
        this.pulses = 0;
        this.trigger = { pressed: false, touched: false, value: 0 };
        // The colors in the middle of both eyes after the next frame of the session, which `readEyes` asks for.
        this.eyesAsked = false;
        this.eyes = null;
        const released = { pressed: false, touched: false, value: 0 };
        const motor = {
            pulse: async () => {
                this.pulses += 1;
                return true;
            },
        };
        this.controller = { handedness: "right", targetRayMode: "tracked-pointer", profiles: ["haylen-controller"], targetRaySpace: {}, gripSpace: {}, gamepad: { mapping: "xr-standard", buttons: [this.trigger, released], axes: [0, 0, 0, 0], hapticActuators: [motor] } };
    }

    // The script that a page runs before its own scripts to have the headset.
    static source() {
        return `${FakeHeadsetLayer}\n${FakeHeadset}\nFakeHeadset.install();`;
    }

    static install() {
        const headset = new FakeHeadset();
        globalThis.haylenHeadset = headset;
        Object.defineProperty(Navigator.prototype, "xr", { configurable: true, get: () => headset });
        delete globalThis.XRGPUBinding;
        WebGL2RenderingContext.prototype.makeXRCompatible = async () => {};
        globalThis.XRWebGLLayer = FakeHeadsetLayer;
    }

    async isSessionSupported(mode) {
        return mode === "immersive-vr";
    }

    async requestSession(mode, options) {
        this.asked = { mode, ...options };
        this.session = this.makeSession();
        return this.session;
    }

    makeSession() {
        const session = new EventTarget();
        const state = { visibilityState: "visible", enabledFeatures: FakeHeadset.kFeatures, environmentBlendMode: "opaque", inputSources: [this.controller], renderState: {} };
        return Object.assign(session, state, {
            requestReferenceSpace: async (type) => {
                if (!FakeHeadset.kFeatures.includes(type)) {
                    throw new DOMException(`The headset has no space "${type}".`, "NotSupportedError");
                }

                return new EventTarget();
            },
            updateRenderState: (change) => Object.assign(session.renderState, change),
            requestAnimationFrame: (callback) => requestAnimationFrame((time) => this.play(session, callback, time)),
            end: async () => {
                session.ended = true;
                session.dispatchEvent(new Event("end"));
            },
        });
    }

    play(session, callback, time) {
        if (session.ended) {
            return;
        }

        const pose = (offset) => ({ emulatedPosition: false, transform: { position: { ...this.head, x: this.head.x + offset }, orientation: { x: 0, y: 0, z: 0, w: 1 } } });
        // A field of view of 90 degrees each way.
        const projectionMatrix = new Float32Array([1, 0, 0, 0, 0, 1, 0, 0, 0, 0, -1, -1, 0, 0, -0.2, 0]);
        const view = (eye, offset) => ({ eye, projectionMatrix, transform: pose(offset).transform });
        const views = [view("left", -FakeHeadset.kEyeOffset), view("right", FakeHeadset.kEyeOffset)];
        callback(time, { session, getPose: () => pose(0), getViewerPose: () => ({ ...pose(0), views }) });

        if (this.eyesAsked && session.renderState.baseLayer) {
            this.eyesAsked = false;
            this.eyes = session.renderState.baseLayer.readMiddles();
        }
    }

    async readEyes() {
        this.eyes = null;
        this.eyesAsked = true;
        for (let tries = 0; tries < 300 && this.eyes === null; ++tries) {
            await new Promise((resolve) => setTimeout(resolve, 20));
        }

        return this.eyes;
    }

    press(pressed) {
        Object.assign(this.trigger, { pressed, touched: pressed, value: pressed ? 1 : 0 });
    }

    show(visibilityState) {
        this.session.visibilityState = visibilityState;
        this.session.dispatchEvent(new Event("visibilitychange"));
    }
}
