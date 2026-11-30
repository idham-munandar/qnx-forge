# QNX Forge

**One command from zero to a tested QNX 8.0 target — no hardware required.**

QNX Forge is a Linux host tool that takes a developer from a fresh QNX
Software Development Platform (SDP) 8.0 install to a running, verified
QNX 8.0 target in QEMU, and proves it worked with a readable HTML health
report. It exists for the thousands of developers who joined QNX Everywhere
and have no embedded board on their desk: your laptop *is* the lab.

```console
$ ./qnx-forge            # check -> build -> boot -> report
```

When it finishes, open `out/report.html`: boot result, the real QNX version
banner captured from the target's serial console, boot timing, and a
pass/fail table of startup checks — plus the full serial boot log.

## What it does

1. **Check** — verifies the SDP 8.0 install (`qnxsdp-env.sh`, `QNX_HOST`,
   `QNX_TARGET`), the `qcc` cross-compiler and its x86_64 target,
   `mkqnximage`, QEMU, and the SSH key the guest image is provisioned with.
   Every problem is reported before anything is built.
2. **Build** — creates a QNX 8.0 x86_64 QEMU target image with QNX's own
   `mkqnximage` (reused on later runs unless `--rebuild` is given).
3. **Boot** — starts the image headlessly in QEMU, loading the IFS directly
   (`-kernel`), with the serial console captured to a log file. No display,
   no manual interaction.
4. **Verify** — watches the serial log until QNX reports `Startup complete`
   and prints its login banner (e.g. `QNX noname 8.0.0 ... x86pc x86_64`),
   then shuts the VM down cleanly.
5. **Report** — writes `out/report.html` with the overall result, the
   captured banner, boot time, per-service startup checks (logger, PCI,
   filesystems, sshd, networking) and the complete serial log.

## Requirements

- Linux host (developed and tested on Ubuntu 24.04)
- [QNX SDP 8.0](https://www.qnx.com/products/everywhere) installed
  (free non-commercial licence via QNX Everywhere), default path `~/qnx800`
- `qemu-system-x86_64`
- Python 3 (standard library only — nothing to pip install)
- An SSH keypair at `~/.ssh/id_ed25519.pub` (baked into the guest image by
  `mkqnximage` for later SSH access)
- KVM is used automatically when available; without it QEMU falls back to
  TCG emulation and boots take minutes instead of seconds. QNX Forge is
  patient either way (default boot timeout: 900 s).

## Usage

```console
./qnx-forge                 # full pipeline (default command: run)
./qnx-forge check           # environment checks only
./qnx-forge build           # build/reuse the target image only
./qnx-forge boot            # boot the existing image, capture serial log
./qnx-forge report          # regenerate the HTML report from the last boot
./qnx-forge run --rebuild   # force a clean image rebuild
./qnx-forge run --sdp /path/to/qnx800 --out results/
```

Outputs land in `out/` by default: `serial.log` (raw target console),
`boot-meta.json` (machine-readable boot facts), and `report.html`.

## Why Python?

The CLI is a single Python 3 file using only the standard library. The
pipeline is process orchestration plus log analysis plus HTML generation —
Python does all three portably, with zero installation friction for the
developers this tool serves. (An earlier design note considered Bash; the
log parsing and report generation outgrew it quickly.)

## How it demonstrates QNX

QNX Forge is a host tool *for* QNX 8.0: it drives QNX's own toolchain
(`qcc`, `mkqnximage`, QNX target configuration) to build a genuine QNX 8.0
system image, boots that image on the QEMU target QNX officially supports,
and verifies the running system from its serial console. The target image,
its build files, and a captured real boot log are all produced by the tool
itself — run it and inspect `out/`.

## Roadmap

- In-guest smoke tests over SSH (run your cross-compiled binaries on the
  target and fold their results into the report)
- Guest networking in the default boot profile
- Kernel trace capture rendered as a thread/priority table in the report
- A QNX-native message-passing workload as the flagship test payload

## Licence

MIT — see [LICENSE](LICENSE).

QNX is a trademark of BlackBerry Limited. This is an independent
open-source project, not affiliated with or endorsed by BlackBerry/QNX.
