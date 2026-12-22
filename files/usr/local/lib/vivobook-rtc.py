#!/usr/bin/python3 -IB
"""S3607NA only. Estimate UTC from an NTP sample and the read-only PMIC counter."""
import ctypes
import json
import os
from pathlib import Path
import stat
import sys
import tempfile
import time
import uuid


RTC = Path("/sys/class/rtc/rtc0")
NODE = RTC / "device/of_node"
BOOT = Path("/proc/sys/kernel/random/boot_id")
STAMP = Path("/var/lib/systemd/timesync/clock")
SYNC = Path("/run/systemd/timesync/synchronized")
STATE = Path("/var/lib/vivobook-rtc/anchor.json")
DAY = 86400
EPOCH = 1767225600  # January 2026. The known platform did not exist before then.


class Skip(Exception):
    pass


def need(condition, reason):
    if not condition:
        raise Skip(reason)


def platform():
    need(Path("/proc/device-tree/compatible").read_bytes().split(b"\0")[0] ==
         b"asus,vivobook-s16-s3607na", "another board")
    need((RTC / "name").read_text().strip() == "rtc-pm8xxx c426000.spmi:pmic@0:rtc@6100"
         and (NODE / "compatible").read_bytes() == b"qcom,pmk8350-rtc\0", "RTC changed")
    props = {p.name for p in NODE.iterdir()}
    need("qcom,no-alarm" in props and not props.intersection(
        {"qcom,uefi-rtc-info", "allow-set-time", "nvmem-cells", "start-year"}),
        "clock backend changed")


def read_sample():
    # The PMIC reports integer seconds. Use their midpoint for the estimate.
    before = time.monotonic()
    raw = int((RTC / "since_epoch").read_text())
    now = time.time()
    need(time.monotonic() - before < 0.25, "slow counter read")
    need(0 < raw < EPOCH, "counter outside the expected range")
    return raw, now


def sync_status():
    # Query only. modes is zero. Buffer exceeds struct timex on arm64.
    return ctypes.CDLL(None).adjtimex(ctypes.create_string_buffer(512))


def anchor(boot_id, counter, now, ntp_time, saved_time, status):
    need(status == 0 and now >= EPOCH and 0 <= now - ntp_time <= 2*3600
         and 0 <= now - saved_time <= 120, "network time is unconfirmed or stale")
    return {"boot": str(uuid.UUID(boot_id)), "seconds": counter, "utc": int(now)}


def validated(data):
    need(type(data) is dict and set(data) == {"boot", "seconds", "utc"}, "bad anchor format")
    need(isinstance(data["boot"], str) and str(uuid.UUID(data["boot"])) == data["boot"],
         "invalid anchor boot ID")
    need(type(data["seconds"]) is int and 0 < data["seconds"] < EPOCH
         and type(data["utc"]) is int and EPOCH <= data["utc"] < 2**32, "bad anchor range")


def decide(data, boot_id, counter, now, saved_time, uptime, ntp, status):
    validated(data)
    need(boot_id != data["boot"], "same boot")
    need(not ntp and status == 5, "already synchronized or unknown time status")
    need(0 <= uptime <= 900, "outside early boot")
    # PID 1 sometimes uses only the build epoch before /var becomes available.
    # Apply the bound against the later of realtime and the timesyncd floor.
    need(now - saved_time <= 1800, "clock already beyond the saved floor")
    need(data["utc"] - 120 <= saved_time, "saved time predates calibration")
    elapsed = counter - data["seconds"]
    need(0 < elapsed <= 45*DAY, "counter reset or old calibration")
    target = data["utc"] + elapsed + 0.5
    need(2 < target - max(now, saved_time) <= 14*DAY,
         "correction too small, backwards or excessive")
    return target


def secure_state_dir():
    info = STATE.parent.lstat()
    need(info.st_uid == 0 and stat.S_ISDIR(info.st_mode)
         and info.st_mode & 0o077 == 0, "check state directory")


def save(data):
    validated(data)
    secure_state_dir()
    with tempfile.TemporaryDirectory(dir=STATE.parent) as work:
        out = Path(work) / STATE.name
        with out.open("x") as f:
            os.fchmod(f.fileno(), 0o600)
            json.dump(data, f)
            f.flush()
            os.fsync(f.fileno())
        os.replace(out, STATE)
        fd = os.open(STATE.parent, os.O_DIRECTORY | os.O_RDONLY)
        try:
            os.fsync(fd)
        finally:
            os.close(fd)


def restore(boot_id):
    secure_state_dir()
    info = STATE.lstat()
    need(info.st_uid == 0 and stat.S_ISREG(info.st_mode)
         and info.st_mode & 0o077 == 0 and info.st_size < 1024, "unsafe calibration file")
    data = json.loads(STATE.read_bytes())
    saved = STAMP.stat().st_mtime
    raw, now = read_sample()
    target = decide(data, boot_id, raw, now, saved, time.clock_gettime(time.CLOCK_BOOTTIME),
                    SYNC.exists(), sync_status())
    need(not SYNC.exists() and sync_status() == 5 and abs(time.time()-now) < 0.25
         and STAMP.stat().st_mtime == saved,
         "another clock source took over")
    time.clock_settime(time.CLOCK_REALTIME, target)
    print(f"Advanced Linux UTC by {target-now:.1f} s using elapsed PMIC time")


def main(mode):
    platform()
    boot_id = BOOT.read_text().strip()
    if mode == "restore":
        restore(boot_id)
        return
    ntp = SYNC.stat().st_mtime
    saved = STAMP.stat().st_mtime
    counter, now = read_sample()
    status = sync_status()
    if mode == "status":
        print(f"RTC counter {counter} s, UTC offset {now-counter:.2f} s, "
              f"kernel sync query {status}, NTP age {now-ntp:.0f} s, saved clock age {now-saved:.0f} s")
    data = anchor(boot_id, counter, now, ntp, saved, status)
    if mode == "save":
        save(data)
        print("Saved NTP and raw PMIC counter pair")
    else:
        print("Read-only checks passed. Calibration is available.")


if __name__ == "__main__":
    mode = sys.argv[1:] or ["status"]
    if len(mode) != 1 or mode[0] not in {"status", "save", "restore"}:
        raise SystemExit("Use status, save or restore")
    if mode != ["status"] and (os.geteuid() != 0 or not sys.flags.isolated):
        raise SystemExit("save/restore require an installed, isolated service")
    try:
        main(mode[0])
    except (Skip, OSError, ValueError) as error:
        print(f"Skipped {mode[0]} ({error})")
        if mode == ["status"]:
            raise SystemExit(1)
