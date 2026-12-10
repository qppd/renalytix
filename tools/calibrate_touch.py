#!/usr/bin/env python3
"""
Capture GT911 calibration taps from RenalytixScreen and patch the sketch.

The sketch prints two coordinates per touch while its calibration screen is
open (reachable with the `cal` serial command):

    raw  310, 448   ->   screen   0,   0
    ^^^^^^^^^^^^^^       ^^^^^^^^^^^^^^
    untransformed        what LovyanGFX
    panel reading        currently maps it to

This script drives that screen, walks you through the four corner targets,
takes the median of each tap, fits a linear map from raw to screen
coordinates, and rewrites the four values in the LGFX touch config.

Why a linear fit instead of copying the four raw readings directly?
The corner targets are inset (their centres sit at 40/440 x 40/280, not at the
screen edges), so a raw reading from a target centre is not the same as the
raw reading at the panel edge. Fitting a line through the four centres and
extrapolating to 0 and 479/319 recovers the true edge values.

Usage:
    python tools/calibrate_touch.py --list
    python tools/calibrate_touch.py --port COM5
    python tools/calibrate_touch.py --port COM5 --dry-run

Requires pyserial:  pip install pyserial
"""

import argparse
import re
import shutil
import statistics
import sys
import tempfile
import time

try:
    import serial
except ImportError:
    sys.exit("pyserial is required:  pip install pyserial")

try:
    from serial.tools import list_ports
except ImportError:
    list_ports = None


# --- constants that must match RenalytixScreen.ino -------------------------

SCREEN_W = 480
SCREEN_H = 320

# Corner target centres as placed by build_cal() (64 px boxes at 8 px inset).
TARGETS = {
    "TL": (40, 40),
    "TR": (440, 40),
    "BL": (40, 280),
    "BR": (440, 280),
}
ORDER = ["TL", "TR", "BL", "BR"]

DEFAULT_SKETCH = "src/esp/RenalytixScreen/RenalytixScreen.ino"
RAW_RE = re.compile(r"raw\s+(\d+)\s*,\s*(\d+)\s*->\s*screen\s+(\d+)\s*,\s*(\d+)")

GT911_MAX = 1023  # raw readings above this mean something is badly wrong


# --- geometry -------------------------------------------------------------

def derive(taps):
    """taps: {name: (raw_x, raw_y)} -> dict of edge values + warnings."""
    lx = (taps["TL"][0] + taps["BL"][0]) / 2.0   # raw x at screen x = 40
    rx = (taps["TR"][0] + taps["BR"][0]) / 2.0   # raw x at screen x = 440
    ty = (taps["TL"][1] + taps["TR"][1]) / 2.0   # raw y at screen y = 40
    by = (taps["BL"][1] + taps["BR"][1]) / 2.0   # raw y at screen y = 280

    warnings = []
    if rx <= lx:
        warnings.append(
            "x increases right-to-left (raw %.0f at the left targets, %.0f at "
            "the right). The panel is rotated or mirrored relative to the "
            "default: try changing cfg.offset_rotation in the touch config "
            "rather than swapping these numbers." % (lx, rx)
        )
    if by <= ty:
        warnings.append(
            "y increases bottom-to-top (raw %.0f at the top targets, %.0f at "
            "the bottom). Same offset_rotation advice as above." % (ty, by)
        )

    span_x = abs(rx - lx)
    span_y = abs(by - ty)
    if span_x < 50 and span_y > 100:
        warnings.append(
            "the x span (%.0f) is much smaller than the y span (%.0f); the "
            "touch axes look swapped." % (span_x, span_y)
        )
    elif span_y < 50 and span_x > 100:
        warnings.append(
            "the y span (%.0f) is much smaller than the x span (%.0f); the "
            "touch axes look swapped." % (span_y, span_x)
        )

    ax = (rx - lx) / (TARGETS["TR"][0] - TARGETS["TL"][0])   # 440 - 40
    x_min = lx - ax * TARGETS["TL"][0]
    x_max = x_min + ax * (SCREEN_W - 1)

    ay = (by - ty) / (TARGETS["BL"][1] - TARGETS["TL"][1])   # 280 - 40
    y_min = ty - ay * TARGETS["TL"][1]
    y_max = y_min + ay * (SCREEN_H - 1)

    vals = {
        "x_min": int(round(x_min)),
        "x_max": int(round(x_max)),
        "y_min": int(round(y_min)),
        "y_max": int(round(y_max)),
    }
    for key, v in vals.items():
        if v < -GT911_MAX or v > 2 * GT911_MAX:
            warnings.append("%s = %d is outside a plausible GT911 range; "
                            "the taps may be wrong." % (key, v))
    return vals, warnings


# --- sketch patching ------------------------------------------------------

def patch_sketch(path, values, dry_run=False):
    with open(path, "r", encoding="utf-8", newline="") as f:
        original = f.read()

    text = original
    changed = {}
    for key in ("x_min", "x_max", "y_min", "y_max"):
        pattern = re.compile(r"(cfg\." + key + r"\s*=\s*)(-?\d+)(\s*;)")
        found = pattern.findall(text)
        if len(found) != 1:
            raise RuntimeError(
                "expected exactly one '%s = ...;' in %s, found %d"
                % (key, path, len(found))
            )
        old = int(found[0][1])
        new = values[key]
        changed[key] = (old, new)
        text = pattern.sub(lambda m, v=new: m.group(1) + str(v) + m.group(3), text)

    if not dry_run and text != original:
        with open(path, "w", encoding="utf-8", newline="") as f:
            f.write(text)

    return changed


# --- serial helpers -------------------------------------------------------

def parse(line):
    m = RAW_RE.search(line)
    if not m:
        return None
    return (int(m.group(1)), int(m.group(2)), int(m.group(3)), int(m.group(4)))


def pick_port():
    if list_ports is None:
        return None
    candidates = []
    for p in list_ports.comports():
        desc = "%s %s" % (p.description or "", p.hwid or "")
        if any(k in desc.upper() for k in ("CP210", "CH340", "CH910", "USB-SERIAL",
                                           "USB SERIAL", "SILICON LABS")):
            candidates.append(p.device)
    return candidates[0] if len(candidates) == 1 else None


def collect_tap(ser, name, timeout, settle):
    """Wait for the first raw reading, then take the median of the burst."""
    tx, ty = TARGETS[name]
    print("  Tap the %s target (screen %d,%d) ..." % (name, tx, ty), end="", flush=True)

    first = None
    deadline = time.time() + timeout
    while time.time() < deadline:
        hit = parse(ser.readline().decode("ascii", "replace"))
        if hit:
            first = hit
            break
    if first is None:
        print(" no reading.")
        return None

    samples = [first]
    end = time.time() + settle
    while time.time() < end:
        hit = parse(ser.readline().decode("ascii", "replace"))
        if hit:
            samples.append(hit)

    rx = int(statistics.median(s[0] for s in samples))
    ry = int(statistics.median(s[1] for s in samples))
    # mapped coordinates the firmware currently produces for this tap
    mx = int(statistics.median(s[2] for s in samples))
    my = int(statistics.median(s[3] for s in samples))
    print(" raw %d,%d  (mapped %d,%d)  [%d reading%s]"
          % (rx, ry, mx, my, len(samples), "" if len(samples) == 1 else "s"))
    return (rx, ry, mx, my)


def run(ser, args):
    print("\nSending 'cal' to the panel...")
    ser.write(b"cal\n")
    ser.flush()
    time.sleep(1.0)

    taps = {}
    for name in ORDER:
        result = None
        for attempt in range(1, args.retries + 1):
            result = collect_tap(ser, name, args.timeout, args.settle)
            if result:
                break
            print("  (retry %d/%d - make sure the calibration screen is "
                  "showing)" % (attempt, args.retries))
        if not result:
            print("\nGave up waiting for the %s tap. Is the board on the "
                  "calibration screen?" % name)
            return 1
        taps[name] = (result[0], result[1])

    print("\n--- readings -------------------------------------------------")
    print("corner   raw x   raw y   expected screen")
    for name in ORDER:
        print("  %-6s %5d   %5d   %d,%d"
              % (name, taps[name][0], taps[name][1],
                 TARGETS[name][0], TARGETS[name][1]))

    values, warnings = derive(taps)

    print("\n--- derived touch range ---------------------------------------")
    for key in ("x_min", "x_max", "y_min", "y_max"):
        print("  %-6s %6d" % (key, values[key]))

    if warnings:
        print("\n--- warnings -------------------------------------------------")
        for w in warnings:
            print("  ! " + w)

    print("\n--- patching %s ---------------------------------" % args.sketch)
    try:
        changed = patch_sketch(args.sketch, values, dry_run=args.dry_run)
    except (RuntimeError, OSError) as exc:
        print("  could not patch the sketch: %s" % exc)
        return 1

    for key, (old, new) in changed.items():
        mark = "" if old == new else "   (was %d)" % old
        print("  %-6s %6d%s" % (key, new, mark))

    if args.dry_run:
        print("\n  --dry-run: the sketch was not modified.")
    else:
        print("\n  written. Rebuild and flash, then send 'cal' again and "
              "check that the mapped coords now land on the corners.")
    return 0


# --- self test (no hardware) ---------------------------------------------

def selftest(args):
    """Exercise derive() and patch_sketch() against synthetic readings."""
    # A panel whose raw range is 14..310 / 5..448, like the reference unit.
    def raw_for(sx, sy):
        rx = 14 + (310 - 14) * sx / (SCREEN_W - 1)
        ry = 5 + (448 - 5) * sy / (SCREEN_H - 1)
        return (int(round(rx)), int(round(ry)))

    taps = {name: raw_for(*TARGETS[name]) for name in ORDER}
    print("synthetic raw taps:")
    for name in ORDER:
        print("  %-3s raw %s" % (name, taps[name]))

    values, warnings = derive(taps)
    print("\nderived:", values)
    errors = [w for w in warnings if "swapped" in w]
    print("warnings:", warnings or "none")

    ok = True
    expected = {"x_min": 14, "x_max": 310, "y_min": 5, "y_max": 448}
    for key, want in expected.items():
        got = values[key]
        if abs(got - want) > 4:
            print("  FAIL %s: got %d, expected ~%d" % (key, got, want))
            ok = False
    if errors:
        print("  FAIL: unexpected swap warning on well-formed data")
        ok = False

    # inverted panel must be reported, not silently written
    inv = {name: (taps[name][0], 460 - taps[name][1]) for name in ORDER}
    _, w2 = derive(inv)
    if not any("bottom-to-top" in w for w in w2):
        print("  FAIL: inverted y was not detected")
        ok = False

    # patch a throwaway copy so the real sketch is untouched
    tmpdir = tempfile.mkdtemp()
    try:
        copy = tmpdir + "/RenalytixScreen.ino"
        shutil.copy(args.sketch, copy)
        changed = patch_sketch(copy, {"x_min": 1, "x_max": 2, "y_min": 3, "y_max": 4})
        with open(copy, encoding="utf-8") as f:
            body = f.read()
        for key, val in (("x_min", 1), ("x_max", 2), ("y_min", 3), ("y_max", 4)):
            if "cfg.%s          = %d;" % (key, val) not in body:
                if not re.search(r"cfg\." + key + r"\s*=\s*%d\s*;" % val, body):
                    print("  FAIL: %s was not patched" % key)
                    ok = False
        print("patch round-trip on a copy:", "ok" if ok else "FAILED")
        _ = changed
    finally:
        shutil.rmtree(tmpdir, ignore_errors=True)

    print("\nSELF TEST:", "PASS" if ok else "FAIL")
    return 0 if ok else 1


# --- main -----------------------------------------------------------------

def main():
    ap = argparse.ArgumentParser(
        description="Capture GT911 calibration taps and patch RenalytixScreen.ino")
    ap.add_argument("--port", help="serial port, e.g. COM5 or /dev/ttyUSB0")
    ap.add_argument("--baud", type=int, default=115200)
    ap.add_argument("--sketch", default=DEFAULT_SKETCH,
                    help="path to RenalytixScreen.ino (default: %(default)s)")
    ap.add_argument("--timeout", type=float, default=25.0,
                    help="seconds to wait for each tap (default: 25)")
    ap.add_argument("--settle", type=float, default=0.8,
                    help="seconds to average after the first reading (default: 0.8)")
    ap.add_argument("--retries", type=int, default=3)
    ap.add_argument("--dry-run", action="store_true",
                    help="report the new values without modifying the sketch")
    ap.add_argument("--list", action="store_true", help="list serial ports and exit")
    ap.add_argument("--self-test", action="store_true",
                    help="verify the maths and patching without hardware")
    args = ap.parse_args()

    if args.list:
        if list_ports is None:
            print("serial.tools.list_ports unavailable")
            return 1
        for p in list_ports.comports():
            print("%-14s %s  [%s]" % (p.device, p.description, p.hwid))
        return 0

    if args.self_test:
        return selftest(args)

    port = args.port or pick_port()
    if not port:
        print("No serial port given and none could be auto-detected.")
        print("Run with --list to see the available ports, then pass --port.")
        return 1

    print("Opening %s at %d baud" % (port, args.baud))
    try:
        ser = serial.Serial(port, args.baud, timeout=0.2,
                            dsrdtr=False, rtscts=False)
    except serial.SerialException as exc:
        print("Could not open %s: %s" % (port, exc))
        return 1

    try:
        time.sleep(2.0)            # opening the port resets the ESP32
        ser.reset_input_buffer()
        return run(ser, args)
    finally:
        ser.close()


if __name__ == "__main__":
    sys.exit(main())
