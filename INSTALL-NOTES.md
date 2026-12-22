# Installing Omarchy on an S3607NA

## The clock bug

The S16's hardware clock reads January 1970. An ISO built before [omarchy-iso#737](https://github.com/omacom/omarchy-iso/pull/737) (merged 2026-12-15) falls back to its own built-in date. That date can be older than the Omarchy signing key, and then the install stops with:

```
gpg: key 8421F6BC798B6132 was created 1 day in the future (time warp or clock problem)
```

An ISO built after #737 should not hit this, but that has not been tested on an S16. If it happens:

1. When the installer fails, choose **Drop to shell**.
2. Check the clock with `date -u`.
3. On any working computer, print the exact command to type:
   ```
   date -u '+date -u -s "%Y-%m-%d %H:%M:%S"'
   ```
4. Type the printed command on the laptop, for example `date -u -s "2026-12-22 02:54:00"`, and check again with `date -u`.
5. Restart the installer **without rebooting**, because a reboot resets the clock:
   ```
   bash /root/.automated_script.sh
   ```
   Typing the script name without `bash` gives "command not found".

Signature checking stays on throughout.

## After installation

Until [omarchy-pkgs#5756](https://github.com/omacom/omarchy-pkgs/pull/5756) and [omarchy#23317](https://github.com/omacom/omarchy/pull/23317) are released, an S3607NA needs the local fixes in [`files/`](files/). The [README](README.md#reproducing-on-another-s3607na) explains how to apply them, and their limits.
