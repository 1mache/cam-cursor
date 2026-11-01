# Cursor Control via `SendInput`: Reference

Assumptions:
- **Relative mapping**: hand **movement** (delta between frames) moves the cursor, like a mouse or trackpad. Hand position in the frame carries no meaning.
- **Frame already mirrored** (`cv::flip(frame, frame, 1)` before detection): hand right → landmark right. No flip in the math.
- **Target = all monitors** (virtual desktop).

## 1. Overview

Pipeline per camera frame:

```
raw landmark (camera px)
  → One Euro filter          (smoothing, §4)
  → delta vs previous frame  (movement vector, §3.1)
  → gain                     (camera → screen vector, §3.2–3.3)
  → [later] normalize by hand size (distance-independent, §3.6)
  → accumulate into double position, clamp to monitor (§3.5, §3.8)
  → SendInput absolute move  (§2)
```

Design choice: **compute the relative motion ourselves, send absolute positions** to the OS. This skips Windows mouse acceleration and gives exact, predictable output.

Prerequisite: DPI awareness set once at startup, before any window or cursor call:

```cpp
SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2); // Win10 1703+
```

Without it, Windows virtualizes coordinates on scaled displays and every pixel number below is off.

---

## 2. `SendInput`

### 2.1 What it is

```cpp
UINT SendInput(UINT cInputs, LPINPUT pInputs, int cbSize);
```

It injects synthetic events into the **system input stream**, the same queue hardware mouse and keyboard events go through. The OS processes them like a real device would: it moves the cursor, finds the window under it, and posts `WM_MOUSEMOVE`, clicks and so on to that window's thread.

Properties:
- **Atomic batch.** All events in one array go in uninterrupted, with no real-device input interleaved. Useful later for click sequences (down + up).
- **Marked injected.** Low-level hooks (`WH_MOUSE_LL`) see the `LLMHF_INJECTED` flag. Normal apps don't care. Some anti-cheat software rejects injected input.
- **UIPI.** You can't inject into windows of a higher integrity level (admin windows, UAC prompts). Blocked calls return `0`, and neither the return value nor `GetLastError` tells you UIPI was the cause.
- **Return value** = number of events actually inserted. Check it `== count`.

Why `SendInput` and not `SetCursorPos`: both move the cursor. `SendInput` goes through the real input path (raw input, hooks, idle timer) and is needed anyway for clicks later.

### 2.2 The data sent: `INPUT` / `MOUSEINPUT`

```cpp
typedef struct tagINPUT {
    DWORD type;            // INPUT_MOUSE / INPUT_KEYBOARD / INPUT_HARDWARE
    union { MOUSEINPUT mi; KEYBDINPUT ki; HARDWAREINPUT hi; };
} INPUT;

typedef struct tagMOUSEINPUT {
    LONG      dx;          // X: absolute (0..65535) or relative (mickeys)
    LONG      dy;          // Y: same
    DWORD     mouseData;   // wheel delta (WHEEL) or X-button id; 0 for move
    DWORD     dwFlags;     // what happened + how to read dx/dy
    DWORD     time;        // timestamp ms; 0 = OS stamps it
    ULONG_PTR dwExtraInfo; // free app tag; readable by hooks / GetMessageExtraInfo
} MOUSEINPUT;
```

Relevant `dwFlags`:

| Flag | Meaning |
|---|---|
| `MOUSEEVENTF_MOVE` | movement happened |
| `MOUSEEVENTF_ABSOLUTE` | `dx`/`dy` = normalized absolute coords. Without it they are relative deltas |
| `MOUSEEVENTF_VIRTUALDESK` | absolute coords span **all monitors**. Without it: primary monitor only |
| `MOUSEEVENTF_MOVE_NOCOALESCE` | don't merge with pending move events (rarely needed) |
| `LEFTDOWN/UP`, `RIGHTDOWN/UP`, `WHEEL`, ... | buttons and wheel, for later |

`cbSize` = `sizeof(INPUT)`. The OS uses it to validate struct layout.

### 2.3 Relative vs absolute `SendInput` mode

These are **not** the same thing as the relative/absolute *mapping*. The mapping is your logic (§3). This is just how the final position is handed to Windows.

**Relative** (no `ABSOLUTE` flag): `dx`/`dy` are deltas in "mickeys". Windows applies the pointer-speed slider and, if "Enhance pointer precision" is on, an acceleration curve, so the same `dx` moves different distances on different machines. It is also integer-only, so sub-pixel deltas are lost. Not used.

**Absolute** (used): `dx`/`dy` in a fixed normalized space:

```
(0, 0)         → top-left corner of virtual desktop
(65535, 65535) → bottom-right corner
```

No acceleration, exact pixels. The relative mapping accumulates its own position (§3.8) and sends that position here.

### 2.4 Pixel → normalized formula

With virtual desktop origin `(vx, vy)` and size `(vw, vh)`:

$$
n_x = \left\lfloor \frac{(x - v_x + 0.5)\cdot 65536}{v_w} \right\rfloor
\qquad
n_y = \left\lfloor \frac{(y - v_y + 0.5)\cdot 65536}{v_h} \right\rfloor
$$

The `+0.5` targets the pixel **center**, so OS-side rounding can't land you on the neighboring pixel. Use 64-bit math: `65536 * x` overflows a 32-bit `LONG` past about 32k px.

### 2.5 Code

```cpp
#include <windows.h>

bool moveCursorTo(int x, int y)
{
    const int vx = GetSystemMetrics(SM_XVIRTUALSCREEN);
    const int vy = GetSystemMetrics(SM_YVIRTUALSCREEN);
    const int vw = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    const int vh = GetSystemMetrics(SM_CYVIRTUALSCREEN);

    INPUT in{};
    in.type       = INPUT_MOUSE;
    in.mi.dx      = static_cast<LONG>(((x - vx) * 65536LL + 32768) / vw);
    in.mi.dy      = static_cast<LONG>(((y - vy) * 65536LL + 32768) / vh);
    in.mi.dwFlags = MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE | MOUSEEVENTF_VIRTUALDESK;

    return SendInput(1, &in, sizeof(INPUT)) == 1;
}
```

Metrics change only when monitors change. Caching them is fine; refresh on `WM_DISPLAYCHANGE` if you ever have a window.

---

## 3. Camera → screen movement vector (relative mapping)

### 3.1 Movement vector in camera space

Tracked point `p_c` (e.g. index tip or palm center) in camera pixels, after smoothing (§4):

$$
\vec d_c = p_c[t] - p_c[t-1]
$$

### 3.2 General linear map

Camera and screen pixels are both square and the frame is already mirrored, so the map is a uniform scale:

$$
\vec d_s = k\,\vec d_c
$$

Rotation and shear: not needed. Add a rotation matrix only if the camera is mounted tilted.

### 3.3 Constant gain (start here)

Simplest `k`: fixed, from the screen-to-camera size ratio:

$$
k = s \cdot \frac{M_w}{W_c}
$$

- `M_w` = width of the current monitor (§3.4), `W_c` = camera frame width.
- `M_w / W_c`: moving the hand across the **whole frame width** moves the cursor across the **whole monitor width**.
- `s` = sensitivity multiplier. Start at `1`. The hand rarely sweeps the full frame, so expect `1.5–3`.

Use **one** `k` for both axes. Separate ratios (`M_w/W_c` for x, `M_h/H_c` for y) differ when the aspect ratios differ: 4:3 camera vs 16:9 screen gives 3 vs 2.25. A circle drawn by hand would become an ellipse.

Per frame:

```
cursor.x += k * (cam.x - prev.x)
cursor.y += k * (cam.y - prev.y)
prev = cam
```

Limitation: speed depends on distance to the camera, since a closer hand means bigger pixel deltas. Fixed by §3.6 once the basic version feels right.

### 3.4 Which monitor: the one under the cursor

Not necessarily the primary one. Take the monitor the cursor is on **at activation**:

```cpp
POINT p;
GetCursorPos(&p);

HMONITOR mon = MonitorFromPoint(p, MONITOR_DEFAULTTONEAREST);
MONITORINFO mi{ sizeof(mi) };          // cbSize must be set
GetMonitorInfo(mon, &mi);

const RECT& r = mi.rcMonitor;          // virtual-desktop coords
int monW = r.right  - r.left;
int monH = r.bottom - r.top;
```

- `rcMonitor` is the whole monitor; `rcWork` excludes the taskbar.
- `MONITOR_DEFAULTTONEAREST` always returns a valid monitor, even for a point in a dead zone.
- Values are physical pixels, provided DPI awareness is set.

Virtual-desktop layout: `(0,0)` is the top-left of the **primary** monitor. A monitor placed left of or above the primary has **negative** `left`/`top`. Never assume coordinates start at 0.

**When to compute `k`: on activation only.** With different monitor resolutions, recomputing every frame makes the speed jump when you cross the border. Fixed per gesture means constant speed, even across monitors.

### 3.5 Crossing monitors and edge clamping

`P_s` lives in virtual-desktop coords, so pushing past monitor A's border lands on monitor B, and Windows moves the cursor there. Dragging across monitors works as long as you **don't clamp to the starting monitor**.

**Problem: runaway accumulator.** Windows clamps the *real* cursor at outer edges and dead zones (monitors of different sizes or offsets), but `P_s` keeps growing:

```
hand pushes right at outer edge:
P_s.x = 3840 → 3900 → 4100 ...   (real cursor stuck at 3839)
hand moves back left:
P_s.x = 4100 → 4000 ...          cursor still stuck until P_s.x < 3840
```

That feels like the cursor is stuck at the edge.

**Fix: clamp to the monitor under the accumulated point**, each frame after adding the delta:

```cpp
POINT target{ LONG(std::lround(_px)), LONG(std::lround(_py)) };
MONITORINFO mi{ sizeof(mi) };
GetMonitorInfo(MonitorFromPoint(target, MONITOR_DEFAULTTONEAREST), &mi);
const RECT& r = mi.rcMonitor;

_px = std::clamp(_px, double(r.left), double(r.right  - 1));
_py = std::clamp(_py, double(r.top),  double(r.bottom - 1));
```

- Point inside a monitor: no-op, and crossing works normally.
- Point past an outer edge or in a dead zone: it snaps to the nearest monitor's edge, with no runaway.
- The clamp is on the double, so sub-pixel accumulation survives. Don't read `GetCursorPos` back each frame; it would truncate to int.

Same behavior as a real mouse.

To lock the cursor to one monitor instead: clamp to the activation monitor's `rcMonitor` and skip the `MonitorFromPoint` lookup.

### 3.6 Hand-size normalization (choosing `k`)

Problem: a hand close to the camera covers more pixels, so the same physical motion gives a bigger `d_c`. Fix: measure movement in **hand widths**, using the palm box (`BOX_X1..BOX_X2`):

$$
w_h = x_2 - x_1 \quad\text{(palm box width, camera px)}
$$

$$
\vec d_s = \frac{G}{w_h}\,\vec d_c
\qquad\Rightarrow\qquad k = \frac{G}{w_h}
$$

`G` = **screen pixels per hand-width of movement**. Example: `G = 1500` means moving the hand by its own width moves the cursor 1500 px. This is the main sensitivity knob; tune by feel.

`w_h` jitters too. Smooth it with a slow EMA (§4.1, small α) or it will modulate speed.

### 3.7 Optional: speed-dependent gain (pointer ballistics)

Slow motion = precision, fast motion = travel. Gain ramps with hand speed `v = |d_c| / (w_h · dt)` (hand-widths per second):

$$
G(v) = G_{min} + (G_{max} - G_{min}) \cdot \operatorname{clamp}\!\left(\frac{v - v_{lo}}{v_{hi} - v_{lo}},\, 0,\, 1\right)
$$

Start with constant `G`. Add this only if crossing the screen feels slow while precision feels fine.

### 3.8 Accumulate and clamp

Keep the cursor position as **double**. Sub-pixel deltas add up instead of being truncated away; without this, slow movements stall.

$$
P_s \leftarrow \operatorname{clamp}(P_s + \vec d_s,\ \text{monitor under } P_s \text{ (§3.5)}),
\qquad \text{send } \operatorname{round}(P_s)
$$

### 3.9 Activation, clutching, re-sync

- **Re-sync on activation:** when the controller becomes active, set `P_s = GetCursorPos()` so control starts where the cursor already is, even if the real mouse moved it in between.
- **Reset the previous point** on activation. Otherwise the first delta is the jump from the hand's position when it was last active, and the cursor teleports.
- **Clutching:** deactivate (the thumb gesture), move the hand back, reactivate, continue. That's how you cover any distance with a small hand range, like lifting a mouse.
- **Detection lost** for a frame: skip it and keep the previous point. If it's lost for long, treat it as deactivation.
- **Real mouse while active:** absolute sends override it, so the cursor snaps back to `P_s`. If you need hand and mouse at once, re-read `GetCursorPos` every frame before adding the delta.

---

## 4. Smoothing

### 4.1 EMA (baseline)

$$
y_t = y_{t-1} + \alpha\,(x_t - y_{t-1}), \qquad 0 < \alpha \le 1
$$

Make it frame-rate independent with time constant `τ` (seconds):

$$
\alpha = 1 - e^{-\Delta t / \tau}
$$

Problem: one fixed trade-off. Small α means no jitter but laggy; big α means responsive but jittery. Hand tracking needs both.

### 4.2 One Euro filter (recommended)

Casiez et al., 2012. It is an EMA whose cutoff frequency **rises with speed**: heavy smoothing when still (kills jitter), light smoothing when moving (kills lag). It's the standard filter for hand and pose tracking.

Per axis, per sample:

$$
\alpha(f_c) = \frac{1}{1 + \dfrac{\tau}{\Delta t}}, \qquad \tau = \frac{1}{2\pi f_c}
$$

$$
\dot x_t = \frac{x_t - \hat x_{t-1}}{\Delta t}, \qquad
\hat{\dot x}_t = \hat{\dot x}_{t-1} + \alpha(f_d)\,(\dot x_t - \hat{\dot x}_{t-1})
$$

$$
f_c = f_{c,min} + \beta\,|\hat{\dot x}_t|
$$

$$
\hat x_t = \hat x_{t-1} + \alpha(f_c)\,(x_t - \hat x_{t-1})
$$

Parameters:

| Param | Role | Start |
|---|---|---|
| `minCutoff` (Hz) | smoothing at rest. Lower = less jitter | 1.0 |
| `beta` | how fast smoothing drops with speed. Higher = less lag | 0.0, then raise |
| `dCutoff` (Hz) | smoothing of the speed estimate | 1.0 (leave it) |

Tuning: set `beta = 0`, hold your hand still, lower `minCutoff` until the jitter is gone. Then move fast and raise `beta` until the lag is gone. `beta` scale depends on units: with camera pixels it is small (~0.001–0.05).

### 4.3 Where to filter

Filter the **position** (the landmark), not the deltas. Filtering deltas lets the error integrate into drift.

### 4.4 Deadzone (optional)

Residual micro-jitter at rest: `if (|d_s| < ε) d_s = 0`, with `ε` ≈ 0.5–1 px. Add it only if One Euro tuning isn't enough. It hurts very slow precise motion.

---

## 5. Full implementation

```cpp
#include <windows.h>
#include <algorithm>
#include <chrono>
#include <cmath>

// ---- §4.2 ----
struct OneEuro {
    double minCutoff = 1.0, beta = 0.0, dCutoff = 1.0;

    double operator()(double raw, double dt) {
        if (!_init) { _init = true; _x = raw; _dx = 0; return raw; }
        _dx += alpha(dCutoff, dt) * ((raw - _x) / dt - _dx);
        _x  += alpha(minCutoff + beta * std::abs(_dx), dt) * (raw - _x);
        return _x;
    }
    void reset() { _init = false; }

private:
    static double alpha(double fc, double dt) {
        const double tau = 1.0 / (2.0 * 3.14159265358979 * fc);
        return 1.0 / (1.0 + tau / dt);
    }
    bool _init = false;
    double _x = 0, _dx = 0;
};

// ---- §3 + §2 ----
struct CursorMover {
    double gain = 1500.0;  // screen px per hand-width (§3.6)

    void activate() {  // call on inactive → active edge (§3.9)
        POINT p; GetCursorPos(&p);
        _px = p.x; _py = p.y;
        _fx.reset(); _fy.reset();
        _hasPrev = false;
    }

    void update(double camX, double camY, double handWidth) {
        const auto now = std::chrono::steady_clock::now();
        const double dt = _hasPrev
            ? std::chrono::duration<double>(now - _lastT).count() : 1.0 / 30;
        _lastT = now;

        const double cx = _fx(camX, dt), cy = _fy(camY, dt);
        _hw = _hasPrev ? _hw + 0.1 * (handWidth - _hw) : handWidth;  // slow EMA §4.1

        if (_hasPrev && _hw > 1.0) {
            const double k = gain / _hw;
            _px += k * (cx - _prevX);
            _py += k * (cy - _prevY);

            // §3.5: clamp to monitor under the accumulated point
            POINT target{ LONG(std::lround(_px)), LONG(std::lround(_py)) };
            MONITORINFO mi{ sizeof(mi) };
            GetMonitorInfo(MonitorFromPoint(target, MONITOR_DEFAULTTONEAREST), &mi);
            const RECT& r = mi.rcMonitor;
            _px = std::clamp(_px, double(r.left), double(r.right  - 1));
            _py = std::clamp(_py, double(r.top),  double(r.bottom - 1));

            const int vx = GetSystemMetrics(SM_XVIRTUALSCREEN);
            const int vy = GetSystemMetrics(SM_YVIRTUALSCREEN);
            const int vw = GetSystemMetrics(SM_CXVIRTUALSCREEN);
            const int vh = GetSystemMetrics(SM_CYVIRTUALSCREEN);
            moveTo(int(std::lround(_px)), int(std::lround(_py)), vx, vy, vw, vh);
        }
        _prevX = cx; _prevY = cy; _hasPrev = true;
    }

private:
    static bool moveTo(int x, int y, int vx, int vy, int vw, int vh) {
        INPUT in{};
        in.type       = INPUT_MOUSE;
        in.mi.dx      = LONG(((x - vx) * 65536LL + 32768) / vw);
        in.mi.dy      = LONG(((y - vy) * 65536LL + 32768) / vh);
        in.mi.dwFlags = MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE | MOUSEEVENTF_VIRTUALDESK;
        return SendInput(1, &in, sizeof(INPUT)) == 1;
    }

    OneEuro _fx, _fy;
    double _px = 0, _py = 0, _prevX = 0, _prevY = 0, _hw = 0;
    bool _hasPrev = false;
    std::chrono::steady_clock::time_point _lastT;
};
```

Wiring into `Controller`: on the `_active` false→true edge call `activate()`. While active, call `update(point.x, point.y, box.x2 - box.x1)` once per frame. Pass float landmark coords, not `cv::Point`, to keep sub-pixel precision.

---

## 6. Tuning checklist

1. Move your hand right: the cursor should go right. If not, the frame isn't mirrored.
2. `gain`: comfortable travel across the screen without overshoot.
3. One Euro `minCutoff` (still hand), then `beta` (fast moves).
4. Only if needed: speed gain (§3.7), deadzone (§4.4).
