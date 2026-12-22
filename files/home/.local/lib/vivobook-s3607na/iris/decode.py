#!/usr/bin/env python3
"""Compare a short local H.264 decode with CPU output. No display or capture."""
import argparse
import hashlib
import os
from pathlib import Path
import stat
import subprocess
import sys

DRIVER = Path("/sys/bus/platform/drivers/qcom-iris")
CODEC = Path("/sys/bus/platform/devices/aa00000.video-codec")
VIDEOS = Path("/sys/class/video4linux")
HARDWARE = "h264_v4l2m2m"


def iris_descriptor():
    """Match the specific decoder in sysfs before exposing just that node."""
    if not CODEC.is_dir() or (CODEC/"driver").resolve() != DRIVER:
        raise RuntimeError("No bound Glymur Iris decoder. No video device opened.")
    if (CODEC/"of_node/compatible").read_bytes().split(b"\0")[0] != b"qcom,glymur-iris":
        raise RuntimeError("Unexpected video platform")
    nodes = [v for v in VIDEOS.glob("video*") if v.name[5:].isdigit()
             and (v/"device").resolve() == CODEC.resolve()
             and (v/"name").read_text().strip() == "qcom-iris-decoder"]
    if len(nodes) != 1:
        raise RuntimeError("Expected one Iris decoder on the platform codec")
    node = nodes[0]
    # O_PATH holds the identified node through sandbox setup without starting I/O.
    fd = os.open("/dev/"+node.name, os.O_PATH | os.O_NOFOLLOW)
    info = os.fstat(fd)
    dev = f"{os.major(info.st_rdev)}:{os.minor(info.st_rdev)}"
    if not (stat.S_ISCHR(info.st_mode) and dev == (node/"dev").read_text().strip()
            and Path("/sys/dev/char", dev).resolve() == node.resolve()
            and (node/"device/driver").resolve() == DRIVER):
        os.close(fd)
        raise RuntimeError("Device identity changed")
    print(f"Isolating {node.name} on {CODEC.name} as /dev/video0")
    return fd


def ffmpeg(options, data=b"", fd=None, trace=False):
    sandbox = ["/usr/bin/bwrap", "--unshare-all", "--die-with-parent", "--clearenv",
               "--ro-bind", "/usr", "/usr", "--symlink", "usr/lib", "/lib",
               "--dev", "/dev", "--proc", "/proc"]
    if fd is not None:
        sandbox.extend(["--dev-bind", f"/proc/self/fd/{fd}", "/dev/video0"])
    cmd = sandbox + ["--", "/usr/bin/ffmpeg", "-hide_banner", "-nostdin",
                     "-loglevel", "debug" if trace else "warning", "-xerror", "-filter_threads", "1",
                     "-threads", "1"] + options
    proc = subprocess.run(cmd, input=data, capture_output=True, timeout=15,
                          pass_fds=() if fd is None else (fd,))
    log = proc.stderr.decode(errors="replace").strip()
    if trace:
        for line in log.splitlines():
            if any(s in line.lower() for s in ("v4l2m2m @", "driver decode error",
                       "corrupt decoded", "packets read", "frames decoded", "decoding errors",
                       "frames encoded", "error processing packet", "video: h264")):
                print(line, file=sys.stderr)
        print(f"Decoder returned {len(proc.stdout)} raw bytes, status {proc.returncode}", file=sys.stderr)
    if proc.returncode or "driver decode error" in log or "corrupt decoded frame" in log:
        raise RuntimeError((log.splitlines()[-1] if trace and log else log) or
                           f"Sandbox exited with status {proc.returncode}")
    return proc.stdout


def decode(clip, decoder, fd=None, via_nv12=False, trace=False):
    opts = ["-f", "h264", "-c:v", decoder, "-i", "pipe:0", "-map", "0:v:0",
            "-fps_mode", "passthrough", "-threads", "1"]
    if via_nv12:
        opts.extend(["-vf", "format=nv12,format=yuv420p"])
    return ffmpeg(opts + ["-pix_fmt", "yuv420p", "-f", "rawvideo", "pipe:1"], clip, fd, trace)


def compare(reference, actual, frames, size):
    if len(reference) != size * frames or len(actual) != len(reference):
        raise RuntimeError(f"Expected {frames} frames. Received {len(actual)} bytes.")
    for i in range(frames):
        frame = slice(i * size, (i + 1) * size)
        if reference[frame] != actual[frame]:
            raise RuntimeError(f"Pixel mismatch on frame {i + 1}")
    return hashlib.sha256(actual).hexdigest()


def test(hardware, hd=False, trace=False):
    if os.geteuid() == 0:
        raise RuntimeError("Run as a regular desktop user")
    fd = iris_descriptor() if hardware else None
    try:
        width, height, frames, fps = (1280, 720, 24, 30) if hd else (640, 384, 12, 24)
        size = width * height * 3 // 2
        encoder = (["-preset", "veryfast", "-profile:v", "high", "-level:v", "3.1",
                    "-x264-params", "aud=1:repeat-headers=1:scenecut=0"] if hd
                   else ["-preset", "ultrafast"])
        clip = ffmpeg(["-f", "lavfi", "-i", f"testsrc2=s={width}x{height}:r={fps}",
                       "-frames:v", str(frames), "-c:v", "libx264", "-threads", "1",
                       *encoder, "-bf", "0", "-pix_fmt", "yuv420p",
                       "-f", "h264", "pipe:1"])
        reference = decode(clip, "h264")
        if len(reference) != size * frames:
            raise RuntimeError("Invalid software reference")
        if trace:
            print(f"Reference {width}x{height} {frames} frames", hashlib.sha256(reference).hexdigest(), flush=True)
        if hardware:
            actual = decode(clip, HARDWARE, fd, trace=trace)
            print("Iris H.264 frame match", frames, compare(reference, actual, frames, size))
            return
        actual = decode(clip, "h264", via_nv12=True)
        digest = compare(reference, actual, frames, size)
        for invalid in [actual[:-size], bytes([actual[0] ^ 1]) + actual[1:]]:
            try:
                compare(reference, invalid, frames, size)
            except RuntimeError:
                continue
            raise RuntimeError("Accepted missing or corrupt output")
        # The empty private /dev must produce an error, never a CPU fallback.
        try:
            decode(clip, HARDWARE)
        except RuntimeError as error:
            if "Could not find a valid device" not in str(error):
                raise
        else:
            raise RuntimeError("Hardware decoder succeeded without its device")
        print("Offline only. CPU and NV12 roundtrip match", frames, digest)
        print("Missing frame, changed pixel and absent hardware all rejected.")
    finally:
        if fd is not None:
            os.close(fd)


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__)
    mode = ap.add_mutually_exclusive_group(required=True)
    mode.add_argument("--self-test", action="store_true", help="CPU and negative controls only")
    mode.add_argument("--iris", action="store_true", help="exercise only the bound Iris decoder")
    ap.add_argument("--hd", action="store_true", help="use a 24-frame 720p High profile sample")
    ap.add_argument("--trace", action="store_true", help="include driver diagnostics without any frame data")
    try:
        args = ap.parse_args()
        test(args.iris, args.hd, args.trace)
    except (OSError, RuntimeError, subprocess.TimeoutExpired) as error:
        print(error, file=sys.stderr)
        sys.exit(1)
