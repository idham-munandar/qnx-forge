# From Zero to a Tested QNX 8.0 Target — No Hardware Required

*A hands-on codelab: build a QNX 8.0 system image, boot it in QEMU,
log in over SSH, run a native QNX message-passing workload on the
target, capture a kernel trace, and read the evidence — all from a
Linux laptop, in one command, with every step explained.*

**Time:** ~30 minutes, most of it the one-time SDP download.
**Level:** beginner. No embedded board, no prior QNX experience.
**You will finish with:** a running QNX 8.0 target you can SSH into,
your own cross-compiled program executing on it, measured
message-passing latency with priority inheritance proven two ways,
and an HTML health report you can hand to a teammate or CI.

> Written for the QNX Global Hackathon (Best Codelab/Tutorial lane).
> Companion project: **QNX Forge**, the open-source tool this codelab
> teaches. QNX is a trademark of BlackBerry Limited; this is an
> independent tutorial, not affiliated with or endorsed by
> BlackBerry/QNX.

---

## Why this codelab exists

QNX Everywhere gave tens of thousands of developers a free
non-commercial licence for the QNX 8.0 Software Development Platform
(SDP). Most of them have no Raspberry Pi 5, no automotive board, no
hardware at all — and the first hour with a new real-time OS is
usually spent fighting setup: Is the toolchain installed correctly?
Did the image build? Why won't sshd start? Is the thing on screen
actually QNX, and can I run *my* code on it?

This codelab removes that hour. You will use QNX's own supported
QEMU target, QNX's own image builder (`mkqnximage`), and QNX's own
cross-compiler (`qcc`) — orchestrated by QNX Forge so each step is
checked and the result is *proven*, not assumed. Along the way you
will learn the four ideas that make QNX QNX:

1. **The target image** — a bootable IFS (image filesystem) plus a
   disk, built by `mkqnximage`, 100% stock.
2. **The microkernel at runtime** — `procnto-smp-instr`, the
   instrumented kernel, and the services that come up on the serial
   console.
3. **Native message passing** — `ChannelCreate` / `ConnectAttach` /
   `MsgSend` / `MsgReceive` / `MsgReply`, the synchronous IPC the
   whole OS is built on, including **priority inheritance**.
4. **Kernel tracing** — `tracelogger` on the target,
   `traceprinter` on the host, and how to read who was actually
   running, at what priority.

## What you need

| Requirement | Notes |
|---|---|
| Linux host | Developed and tested on Ubuntu 24.04 (a documented SDP 8.0 host). |
| QNX SDP 8.0 | Free non-commercial licence via [QNX Everywhere](https://www.qnx.com/products/everywhere). Default install path `~/qnx800`. Budget ~7 GB download + install. |
| `qemu-system-x86_64` | `sudo apt install qemu-system-x86` on Ubuntu. |
| Python 3 | Standard library only — nothing to `pip install`. |
| SSH keypair | Both halves: `~/.ssh/id_ed25519.pub` is baked into the guest image, and the private key logs you in. Create the pair with `ssh-keygen -t ed25519` if needed. Also assumed: `git` and an SSH client. |
| KVM | Optional. Used automatically when `/dev/kvm` exists; without it QEMU falls back to TCG emulation and everything still works (boot-to-banner ≈ 8 s in our tests). |

New to QNX? Create a myQNX account, accept the QNX Everywhere
non-commercial licence, then install SDP 8.0 with QNX Software
Center following QNX's own install guide — this codelab starts
where that guide ends, with the SDP at `~/qnx800`.

⚠️ **One warning before you install:** do **not** install the Quick
Start QEMU image package (`com.qnx.qnx800.quickstart.qemu`) — its
listed installed size is 20 GB. You don't need it: in Step 2 you will
build the target image locally with `mkqnximage` (a fraction of that size),
which is the documented, rehearsed path.

---

## Step 0 — Get QNX Forge

```console
$ git clone <repository URL from the project page / submission link>
$ cd qnx-forge
$ ./qnx-forge --help
```

You should see five subcommands — `run` (the full pipeline),
`check`, `build`, `boot`, `report` — and options including `--sdp`,
`--rebuild`, `--cpu`, and `--no-ssh-test`. The whole tool is a
single Python 3 file; keep it open in an editor as you go. Every
step below names the function that implements it, so the codelab
doubles as a guided tour of the code.

**Checkpoint:** `--help` prints usage and exits 0. If Python 3 is
missing, install it first — nothing else in this codelab needs
installing beyond the table above.

## Step 1 — Verify your environment before building anything

The most common beginner failure is discovering a broken toolchain
*after* a long build. QNX Forge checks first:

```console
$ ./qnx-forge check
```

Expected output (paths will match your machine):

```console
[qnx-forge] PASS  SDP directory  /home/you/qnx800
[qnx-forge] PASS  SDP env script
[qnx-forge] PASS  QNX_HOST set  /home/you/qnx800/host/linux/x86_64
[qnx-forge] PASS  QNX_TARGET set  /home/you/qnx800/target/qnx
[qnx-forge] PASS  qcc on PATH  /home/you/qnx800/host/linux/x86_64/usr/bin/qcc
[qnx-forge] PASS  qcc x86_64 target (gcc)  12.2.0
[qnx-forge] PASS  mkqnximage present  /home/you/qnx800/host/common/bin/mkqnximage
[qnx-forge] PASS  qemu-system-x86_64  /usr/bin/qemu-system-x86_64
[qnx-forge] PASS  QEMU version  QEMU emulator version 8.2.2 …
[qnx-forge] PASS  /dev/kvm (absent = TCG emulation, slower boots)  absent (TCG)
[qnx-forge] PASS  SSH public key for guest  /home/you/.ssh/id_ed25519.pub
[qnx-forge] environment check: ALL PASS
```

What each line is really proving (`cmd_check()` in the CLI):

- **`qnxsdp-env.sh`** is the script that sets `QNX_HOST` (host tools)
  and `QNX_TARGET` (target headers/libraries). If these are wrong,
  `qcc` refuses to work with *"The QNX_HOST/QNX_TARGET environment
  variables must be set"* — the check sources the script the same
  way the build will, so a PASS here means the build sees a working
  environment.
- **`qcc` x86_64 target** confirms the cross-compiler can actually
  target the QEMU machine you are about to boot, not just that a
  binary exists.
- **`mkqnximage`** lives in `<sdp>/host/common/bin` — a sibling of
  `QNX_HOST`, easy to miss when hunting by hand.
- **`/dev/kvm` absent is a PASS, not a failure.** It only changes
  speed and one QEMU flag (Step 3's troubleshooting box). A laptop
  without virtualisation extensions is a fully supported setup for
  this codelab.
- **The SSH public key** will be provisioned into the guest image in
  Step 2. No key, no login — better to learn that now.

**Checkpoint:** every line says `PASS`. Fix any `FAIL` before
continuing; the detail column tells you exactly what is missing.
If your SDP is not at `~/qnx800`, pass `--sdp /path/to/qnx800` to
every command from here on.

## Step 2 — Build the QNX 8.0 target image

```console
$ ./qnx-forge build
```

Under the hood (`cmd_build()`) this runs QNX's own image builder:

```console
mkqnximage --type=qemu --arch=x86_64 --ssh-ident=$HOME/.ssh/id_ed25519.pub --noprompt
# (simplified; --rebuild adds --clean — see cmd_build() for the exact call)
```

Three things to understand about what you just made, in
`work/image/output/`:

- **`ifs.bin`** — the IFS (image filesystem): the microkernel
  (`procnto-smp-instr`, the *instrumented* build — remember this in
  Step 6), the startup program, and the core services, in one
  bootable image. QEMU will load it directly with `-kernel`.
- **`disk-qemu.vmdk`** — the target's disk: the data filesystem
  (`/data`) where sshd keeps its host keys and privilege-separation
  directory.
- **Your SSH key is already inside.** `--ssh-ident` provisions the
  guest so root can log in with key auth and no password. The image
  is otherwise **100% stock** — QNX Forge never patches the guest.
  That matters: anything that works here works on an image you
  built by hand.

The first build takes seconds (9 s in our first run; IFS ≈ 11 MB).
Later runs reuse the image; `--rebuild` forces a clean one — you
will want that after changing your SSH key.

**Checkpoint:** `work/image/output/` contains `ifs.bin` and
`disk-qemu.vmdk`. Re-running `./qnx-forge build` reuses them instead
of rebuilding.

## Step 3 — Boot QNX in QEMU and read the serial console

```console
$ ./qnx-forge boot --no-ssh-test
```

This starts QEMU headlessly (`cmd_boot()`): IFS via `-kernel`, disk
as IDE, 1 GB RAM, 2 vCPUs, serial console captured to
`out/serial.log`, and user networking with an SSH host-forward
(`hostfwd=tcp::2222-:22`) plus a virtio network device. No display,
no manual interaction. QNX Forge polls the serial log until QNX
reports `Startup complete` and prints its login banner, then shuts
the VM down cleanly.

Open `out/serial.log`. You are reading the target's own console —
the ground truth for everything the report later claims. Find:

- the service startup lines (networking via `io-sock`, `dhcpcd`,
  `Starting sshd`, …),
- `Startup complete`,
- the banner, e.g.
  `QNX noname 8.0.0 2026/10/30-09:10:05EDT x86pc x86_64`
  (the date is the `procnto` build stamp, not your clock — expected).

Boot-to-banner was **8.0 s** under TCG emulation in our proof runs
(26 s on the very first cold run). If you have KVM it is faster.

> ### 🛠 Troubleshooting — sshd crashes at startup under QEMU TCG
>
> **Symptom.** The stock image boots, but the serial log shows
> `Starting sshd` followed by `Memory fault (core dumped)`, and SSH
> never answers. This is the single most likely way your first QNX
> session dies, and it is **not your image's fault**.
>
> We verified each suspect directly on the target: the
> privilege-separation directory (`/data/var/chroot/sshd`) exists,
> the `sshd` user exists, host keys are pre-generated, and every
> path in `sshd_config` matches an installed binary. `sshd -t` alone
> reproduces the crash (exit code 139, core in
> `/data/var/dumper/sshd.core`) during startup initialisation.
>
> **Root cause.** The stock sshd is OpenSSH 10.4 linked against
> OpenSSL 3.0, whose initialisation probes CPU features and runs
> optimised code paths selected from them. Under QEMU's TCG
> emulation with a modern virtual CPU, some of those paths fault.
> Two independent proofs:
>
> 1. `OPENSSL_ia32cap=0 sshd -t` — masking OpenSSL's CPU-feature
>    detection — exits 0, and a daemon started with that variable
>    serves real SSH logins on the very same image.
> 2. A CPU-model matrix (QEMU 8.2.2, identical image):
>
>    | QEMU CPU model | Kernel boots | sshd survives |
>    |---|---|---|
>    | qemu64 / Nehalem / SandyBridge | ✗ | — |
>    | **IvyBridge** | ✓ | ✓ |
>    | Haswell / Skylake-Client / `max` | ✓ | ✗ (memory fault) |
>
>    The fault tracks the AVX2-era feature set, not the guest.
>
> **Fix.** Pick the CPU model by hypervisor: `max` when `/dev/kvm`
> exists (the guest sees the real CPU; no emulation artifact),
> `IvyBridge` under TCG — the newest model that both boots this
> kernel and keeps sshd alive. That is what QNX Forge does by
> default (`pick_cpu()`); `--cpu` overrides it, so you can reproduce
> the crash yourself with `./qnx-forge boot --cpu Haswell --no-ssh-test` and watch
> the serial log. On real hardware this is a non-issue.

**Checkpoint:** `out/serial.log` ends with `Startup complete` and
the QNX 8.0.0 banner, with zero `Memory fault` lines.

## Step 4 — Log in to the target over SSH

Now the full pipeline, which keeps the VM up after the banner and
tests it from inside:

```console
$ ./qnx-forge run
```

While it runs, QNX Forge polls sshd on the forwarded port, then logs
in as root with your key and records (`out/ssh-results.json`):

- `uname -a` →
  `QNX noname 8.0.0 2026/10/30-09:10:05EDT x86pc x86_64`
- `ifconfig vtnet0` → the guest's virtio interface with a DHCP
  address (`inet 10.0.2.15 … status: active`). The stock guest
  scripts (`io-sock -d vtnet_pci`, `if_up`, `dhcpcd`) did this —
  no image rebuild was needed, only the QEMU network devices from
  Step 3.
- `pidin` → the process/thread table. Look at the first rows:
  `procnto-smp-instr` itself, with its interrupt and idle threads.
  This is a microkernel: drivers and services are ordinary
  processes, and `pidin` is how you see them.

Want to explore by hand? There is no keep-running mode yet, but
during a `run` the guest is reachable for a brief window on the
forwarded port (2222 by default; `--ssh-port` changes it) from a
second terminal:
`ssh -p 2222 -i ~/.ssh/id_ed25519 -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null root@127.0.0.1`
(the options skip the host-key prompt for this throwaway guest).

**Checkpoint:** the run exits 0 and `out/ssh-results.json` shows
`"login_ok": true` with every check `PASS`.

## Step 5 — Run your own code on the target

A booted target you cannot program is a screensaver. QNX Forge
cross-compiles two payloads with `qcc` at run time, copies them to
the guest over SSH, and executes them there.

**Payload 1 — the smoke test** (`payload/hello_qnx.c`) prints a
marker plus `uname()` facts from inside the guest:

```console
QNX_FORGE_PAYLOAD_OK
sysname=QNX nodename=noname release=8.0.0 version=2026/10/30-09:10:05EDT machine=x86pc
pid=802837 uid=0
```

That `release=8.0.0` line is your binary, compiled on the host,
reporting the OS it is actually running on.

**Payload 2 — the flagship: native message passing**
(`payload/msgpass.c`). This is the heart of QNX, so read it before
you run it. A server thread owns a channel and answers requests; a
client thread connects and times synchronous round trips:

```c
/* server thread */
g_chid = ChannelCreate(0);
int rcvid = MsgReceive(g_chid, &req, sizeof(req), NULL);
rep.checksum = checksum_of(req.payload, req.payload_len);
rep.server_prio = my_effective_prio();
MsgReply(rcvid, 0, &rep, sizeof(rep));

/* client thread */
int coid = ConnectAttach(0, getpid(), g_chid, _NTO_SIDE_CHANNEL, 0);
t0 = ClockCycles();
MsgSend(coid, &req, /* header + payload */, &rep, sizeof(rep));
t1 = ClockCycles();
```

Key ideas, in the order the code teaches them:

- **`MsgSend` is synchronous.** The client blocks until the server
  replies; the microkernel copies the message, schedules the server,
  and unblocks the client with the reply. No sockets, no pipes, no
  shared-memory protocol to invent — this *is* the OS's IPC, the
  same mechanism drivers and services use.
- **Every reply is verified.** The server returns an FNV-1a checksum
  of the payload; the client checks it. A corrupted or dropped
  message is a failed check, not a silent pass.
- **Priority inheritance is deliberate and observable.** The server's
  base priority is **10**, the client's is **21** (`SCHED_FIFO`).
  While the server handles a message, QNX runs it at the *sender's*
  priority so a high-priority client is never stuck behind unrelated
  medium-priority work — and the reply reports the server's
  effective priority from inside the receive/reply window. Watch it
  read **21, not 10**.
- **Latency is measured on-target** with `ClockCycles()`, converted
  with the syspage cycles-per-second rate — no host-side timing
  guesses.

Measured on the target (QEMU TCG emulation; expect far lower on
real hardware or KVM):

| Message size | Round trips | Min | Avg | p50 | p95 | p99 | Max |
|---|---|---|---|---|---|---|---|
| 64 B | 1,500 | 24.3 µs | 32.6 µs | 29.0 µs | 53.8 µs | 113.5 µs | 227.0 µs |
| 1 KiB | 400 | 28.7 µs | 35.5 µs | 32.2 µs | 54.6 µs | 101.4 µs | 281.0 µs |

1,900 messages, **0 errors**, server effective priority observed:
**21** (base 10 — inheritance confirmed). Your numbers will jitter
by a few µs between runs under emulation; the shape — tens of
microseconds, p50 close to avg, a long thin tail — is the lesson.

**Try it yourself:** in `payload/msgpass.c`, change the server's
base priority to 30 (above the client) — and update the hardcoded
`server_base_prio=10` label in its `printf` to match — then re-run.
Predict first: what will `server_effective_prio` read now, and why?
(Inheritance only ever *raises* a server to the client's priority;
it never lowers one. Note the host tool's `(base 10 …)` label is
hardcoded too — a good first patch to send.) Then change the phase
sizes and watch the latency table move.

**Checkpoint:** the console shows
`[qnx-forge] SSH PASS  Flagship workload: … 1,900 round trips · 64 B
avg … µs · 1 KiB avg … µs · server effective prio 21 (base 10 —
priority inheritance)`, and the workload's raw output in
`out/ssh-results.json` ends with `QNX_FORGE_MSGPASS_OK`.

## Step 6 — Capture and read a kernel trace

Remember that the stock image boots the **instrumented** kernel
(`procnto-smp-instr`) and ships `tracelogger`. That means you can
record what the kernel actually did while your workload ran — no
image changes needed.

During Step 5's workload, QNX Forge captures an 8-second wide-event
trace in the guest:

```console
tracelogger -s 8 -S 8M -F 1 -w -f /tmp/forge.kev   # run in background in the guest
```

(kernel-call class filtered out), fetches `trace.kev` back over SSH,
and decodes it on the host with the SDP's `traceprinter` into
`out/trace.txt` plus a busiest-threads table in the report
(pid:tid, process name from `PROCCREATE_NAME` events, priorities
seen, event count, share).

In our proof run the trace was **1,149,589 bytes, ~40k events
decoded** — and the two busiest threads in the *entire system* were
the workload's own client (8,469 events) and server (4,134). Best
of all, the server thread's trace record shows priorities **10 and
21**: its own, and the inherited one. The kernel trace independently
corroborates what the workload reported about itself in Step 5.
That is what evidence looks like.

**Checkpoint:** `out/trace.kev` and `out/trace.txt` exist, and the
report's trace table lists your workload's threads at the top.

## Step 7 — Read the health report like a reviewer

```console
$ xdg-open out/report.html
```

`out/report.html` is the deliverable of the whole pipeline
(`cmd_report()`): overall result, the captured banner, boot time,
per-service startup checks parsed from the serial log, the SSH
check results with their captured output, the workload latency
table, and the trace's busiest-threads table — plus the full serial
log. A healthy run's badge reads **PASS** with **13 PASS rows**
(7 serial-log + 6 SSH, including the flagship workload — count
them).

Read it critically, the way a judge or a teammate would:

- Is the banner the target's own words, or the tool's claim? (The
  serial log is attached — check.)
- Does the SSH section show *captured output*, or just ticks?
- Do the workload numbers and the trace table agree with each
  other?

Everything in `out/` is machine-readable too: `boot-meta.json`
(boot facts, exact QEMU command line), `ssh-results.json` (checks,
workload statistics, trace metadata), `serial.log`, `trace.kev`,
`trace.txt`. That is deliberate: drop the folder into CI as an
artifact and a red build explains itself.

**Checkpoint:** report overall **PASS** with 13 PASS rows, and you can point
to the serial-log line behind every claim.

## Where to go next

1. **Your own payload.** Replace `payload/hello_qnx.c` with your
   program and re-run — or add a third payload by extending
   `run_ssh_tests()` in the CLI the same way (cross-compile with
   `qcc`, copy over SSH, run on target). You now have a
   edit-compile-run loop against real QNX 8.0 with no board.
2. **Split the message passing across processes.** Move the server
   into its own program and find its channel by name — you have just
   reinvented how QNX resource managers and drivers are structured.
3. **Break it on purpose.** `--cpu Haswell` (Step 3's box),
   `--no-ssh-test`, a wrong `--sdp` path. Read how each failure is
   reported; a tool that fails loudly is a tool you can trust in CI.
4. **aarch64.** The SDP and `mkqnximage` already speak it; QNX
   Forge's roadmap includes the aarch64 QEMU target next.
5. **Real hardware.** The concepts — image building, SSH access,
   payloads, tracing — transfer to a Raspberry Pi 5 or any supported
   board; the x86_64 image and binaries do not, so rebuild for the
   board's architecture (aarch64) with the same `mkqnximage`/`qcc`
   flow.

## What you learned

- How to verify an SDP 8.0 install *before* it can waste your time
  (`qnxsdp-env.sh`, `QNX_HOST`/`QNX_TARGET`, `qcc`, `mkqnximage`).
- How a QNX target image is built (`mkqnximage`, IFS + disk, stock
  guest, SSH key provisioned) and booted headlessly in QEMU with a
  serial console you can trust.
- Why sshd can crash under TCG emulation (OpenSSL CPU-feature paths
  vs. the virtual CPU model) and the one-flag fix.
- How to reach the target over SSH, inspect it with `uname`,
  `ifconfig`, and `pidin`, and run your own cross-compiled code on
  it.
- QNX's signature technology — synchronous native message passing
  with priority inheritance — measured on-target and corroborated
  by a kernel trace you captured and decoded yourself.
- How to package all of it as evidence: a health report plus
  machine-readable artifacts.

From zero to a tested QNX 8.0 target, no hardware required. Your
laptop is the lab — now go build something real-time on it.

---

*QNX Forge is open source under the MIT licence. This codelab was
authored during the QNX Global Hackathon submission period and
teaches the workflow end to end; every command and output above was
captured from real runs against QNX SDP 8.0 and the stock QEMU
target image.*
