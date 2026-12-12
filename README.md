# QNX Forge

**One command from zero to a tested QNX 8.0 target — no hardware required.**

QNX Forge is a Linux host tool that takes a developer from a fresh QNX
Software Development Platform (SDP) 8.0 install to a running, verified
QNX 8.0 target in QEMU — and proves it worked with a readable HTML
health report. It exists for the thousands of developers who joined
QNX Everywhere and have no embedded board on their desk: your laptop
*is* the lab.

```console
$ ./qnx-forge            # check -> build -> boot -> test -> report
```

When it finishes, open `out/report.html`. It shows the boot result,
the real QNX version banner captured from the target's serial console,
per-service startup checks, SSH test results, latency statistics from
a native QNX message-passing workload that ran *on the target*, and a
thread/priority summary decoded from a kernel trace captured during
that workload — plus the full serial boot log.

## Quick start

```console
git clone https://github.com/idham-munandar/qnx-forge.git
cd qnx-forge
./qnx-forge check   # verify the SDP / QEMU / SSH-key environment first
./qnx-forge         # full pipeline; then open out/report.html
```

New to QNX? Follow the step-by-step companion tutorial,
[CODELAB.md](CODELAB.md) — *"From Zero to a Tested QNX 8.0 Target — No
Hardware Required"* — which explains every step with checkpoints.

## What it does

1. **Check** — verifies the SDP 8.0 install (`qnxsdp-env.sh`,
   `QNX_HOST`, `QNX_TARGET`), the `qcc` cross-compiler and its x86_64
   target, `mkqnximage`, QEMU, and the SSH key the guest image is
   provisioned with. Every problem is reported before anything is
   built.
2. **Build** — creates a QNX 8.0 x86_64 QEMU target image with QNX's
   own `mkqnximage` (reused on later runs unless `--rebuild` is
   given). The image is 100% stock — QNX Forge never patches the
   guest.
3. **Boot** — starts the image headlessly in QEMU, loading the IFS
   directly (`-kernel`), with the serial console captured to a log
   file and QEMU user networking with an SSH host-forward. No
   display, no manual interaction.
4. **Verify** — watches the serial log until QNX reports
   `Startup complete` and prints its login banner (e.g.
   `QNX noname 8.0.0 ... x86pc x86_64`).
5. **Test over SSH** — with the VM still up, QNX Forge logs in to the
   guest over SSH (key auth as root), checks the guest's network
   interface, runs `uname`/`pidin`, then cross-compiles two QNX-native
   payloads with `qcc`, copies them to the target and runs them there:
   a smoke payload, and the flagship message-passing workload below.
   (`--no-ssh-test` stops at the banner.)
6. **Trace** — while the flagship workload runs, the guest's own
   `tracelogger` captures a kernel trace (the stock image boots the
   instrumented kernel, `procnto-smp-instr`). The trace file is
   fetched back and decoded on the host with `traceprinter`.
7. **Report** — writes `out/report.html` with the overall result, the
   captured banner, boot time, per-service startup checks, the SSH
   check results with their captured output, the workload's latency
   table, and the trace's busiest-threads table.

A typical run on a KVM-less laptop (QEMU TCG emulation) completes in
under a minute: boot-to-banner ≈ 8 s, **13 of 13 checks PASS**.

## The flagship workload: native message passing

`payload/msgpass.c` is a QNX-native client/server pair, cross-compiled
with `qcc` and executed on the target — not a POSIX socket benchmark.
A server thread owns a channel (`ChannelCreate`) and answers requests
(`MsgReceive`/`MsgReply`); a client thread connects (`ConnectAttach`)
and times synchronous `MsgSend` round trips with `ClockCycles()`.
Every reply carries an FNV-1a checksum of the payload, which the
client verifies: a corrupted or dropped message is a failed check,
not a silent pass.

The server's base priority (10) is deliberately *lower* than the
client's (21). QNX message passing applies priority inheritance, so
while the server handles a message it runs at the client's priority —
and the workload reports the server's effective priority from inside
the receive/reply window to prove it.

Measured on the target (QEMU TCG emulation; expect far lower on real
hardware or KVM):

| Message size | Round trips | Min | Avg | p50 | p95 | p99 | Max |
|---|---|---|---|---|---|---|---|
| 64 B | 1,500 | 24.3 µs | 32.6 µs | 29.0 µs | 53.8 µs | 113.5 µs | 227.0 µs |
| 1 KiB | 400 | 28.7 µs | 35.5 µs | 32.2 µs | 54.6 µs | 101.4 µs | 281.0 µs |

1,900 messages, **0 errors**, server effective priority observed:
**21** (base 10 — inheritance confirmed). The kernel trace tells the
same story from the kernel's side: the workload's two threads are the
two busiest threads in the entire system (20.0% and 9.7% of 42,424
decoded events), and the server thread's trace record shows it at
priorities **10 and 21** — its own, and the inherited one.

## What the report proves

- The SDP toolchain on this host genuinely works: `qcc` cross-compiles
  QNX binaries and `mkqnximage` builds a bootable 8.0 image.
- The image really boots: the banner and every startup service are
  read from the target's own serial console, not assumed.
- The target is reachable and programmable: SSH login, a live network
  interface with a DHCP address, and two independently compiled
  binaries executed on the guest.
- QNX's signature technology — synchronous native message passing with
  priority inheritance — runs correctly on the target, measured, with
  a kernel trace as corroborating evidence.

## Requirements

- Linux host (developed and tested on Ubuntu 24.04)
- [QNX SDP 8.0](https://www.qnx.com/products/everywhere) installed
  (free non-commercial licence via QNX Everywhere), default path
  `~/qnx800`
- `qemu-system-x86_64`
- Python 3 (standard library only — nothing to pip install)
- An SSH keypair at `~/.ssh/id_ed25519.pub` (baked into the guest
  image by `mkqnximage` for SSH access)
- KVM is used automatically when available; without it QEMU falls
  back to TCG emulation and QNX Forge picks a CPU model that keeps
  the stock image healthy — see the troubleshooting note below.

## Usage

```console
./qnx-forge                 # full pipeline (default command: run)
./qnx-forge check           # environment checks only
./qnx-forge build           # build/reuse the target image only
./qnx-forge boot            # boot the existing image, capture serial log
./qnx-forge report          # regenerate the HTML report from the last boot
./qnx-forge run --rebuild   # force a clean image rebuild
./qnx-forge run --sdp /path/to/qnx800 --out results/
./qnx-forge run --cpu Haswell   # override the QEMU CPU model
```

Outputs land in `out/` by default: `report.html` (the health report),
`serial.log` (raw target console), `boot-meta.json` (machine-readable
boot facts), `ssh-results.json` (SSH test-runner results, including
the workload's raw statistics), `trace.kev` (the kernel trace) and
`trace.txt` (its full `traceprinter` decode).

## Troubleshooting

### sshd crashes at startup under QEMU TCG — it's the CPU model, not your image

**Symptom.** The stock QNX 8.0 QEMU image boots fine, but sshd dies
immediately: the serial log shows `Starting sshd` followed by
`Memory fault (core dumped)`, and no SSH login is ever possible.

**What it is not.** The guest configuration is innocent. We verified
each suspect directly on the target: the privilege-separation
directory (`/data/var/chroot/sshd`) exists in the image, the `sshd`
privilege-separation user exists, host keys are pre-generated, and
every path in `sshd_config` (`SshdSessionPath`, `SshdAuthPath`)
matches an installed binary. `sshd -t` alone reproduces the crash
(exit code 139, core in `/data/var/dumper/sshd.core`) — it happens
during startup initialisation, after config parsing, before serving.

**Root cause.** The stock sshd is OpenSSH 10.4 linked against
OpenSSL 3.0, whose initialisation probes CPU features and runs
optimised code paths selected from them. Under QEMU's TCG emulation
with a modern virtual CPU, some of those paths fault. Two independent
proofs:

1. `OPENSSL_ia32cap=0 sshd -t` — which masks OpenSSL's CPU-feature
   detection — exits 0, and a daemon started with that variable
   serves real SSH logins end-to-end on the very same image.
2. A CPU-model matrix (QEMU 8.2.2, identical image) reproduces the
   pattern exactly:

   | QEMU CPU model | Kernel boots | sshd survives |
   |---|---|---|
   | qemu64 / Nehalem / SandyBridge | ✗ | — |
   | **IvyBridge** | ✓ | ✓ |
   | Haswell / Skylake-Client / `max` | ✓ | ✗ (memory fault) |

   The fault tracks the AVX2-era feature set, not the guest.

**Fix.** Pick the CPU model by hypervisor: `max` when `/dev/kvm`
exists (the guest sees the real CPU and there is no emulation
artifact), `IvyBridge` under TCG — the newest model that both boots
this kernel and keeps sshd alive. That is what QNX Forge does by
default (`pick_cpu()` in the CLI); `--cpu` overrides it. The guest
image stays completely stock. On real hardware this is a non-issue.

## Why Python?

The CLI is a single Python 3 file using only the standard library.
The pipeline is process orchestration plus log analysis plus HTML
generation — Python does all three portably, with zero installation
friction for the developers this tool serves. (An earlier design note
considered Bash; the log parsing and report generation outgrew it
quickly.)

## How it demonstrates QNX

QNX Forge is a host tool *for* QNX 8.0: it drives QNX's own toolchain
(`qcc`, `mkqnximage`, QNX target configuration) to build a genuine
QNX 8.0 system image, boots that image on the QEMU target QNX
officially supports, and verifies the running system from its serial
console. On the target it exercises QNX-specific technology, not just
POSIX: native microkernel message passing (`ChannelCreate`,
`ConnectAttach`, `MsgSend`, `MsgReceive`, `MsgReply`), fixed-priority
scheduling with priority inheritance, the instrumented kernel
(`procnto-smp-instr`) with `tracelogger`/`traceprinter`, and QNX
system tools (`pidin`, `io-sock`). The relevant sources are
`payload/msgpass.c` and `payload/hello_qnx.c`; the evidence is the
report and the trace — run it and inspect `out/`.

## Roadmap

- ~~A companion codelab that teaches this workflow step by step~~ —
  done: see [CODELAB.md](CODELAB.md), *"From Zero to a Tested QNX 8.0
  Target — No Hardware Required"* (environment check → image build →
  QEMU boot → SSH → native message passing → kernel trace → health
  report, with checkpoints and the sshd/TCG troubleshooting guide).
- aarch64 target support (the SDP and `mkqnximage` already speak it)
- Optional PDF export of the health report for CI artifacts

## Licence

MIT — see [LICENSE](LICENSE).

QNX is a trademark of BlackBerry Limited. This is an independent
open-source project, not affiliated with or endorsed by BlackBerry/QNX.
