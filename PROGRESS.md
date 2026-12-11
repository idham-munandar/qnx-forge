# QNX Forge — Progress

Last updated: 11 Dec 2026 (demo video done; codelab milestone 8 Dec; phases 1–3 completed 30 Nov).

## Codelab milestone — DONE 8 Dec 2026 (Best Codelab lane, $3,500)

- **CODELAB.md written** (485 lines, English): "From Zero to a Tested
  QNX 8.0 Target — No Hardware Required". Seven steps with a
  checkpoint each: environment check → mkqnximage build → QEMU boot +
  serial console (incl. the sshd/OpenSSL/TCG CPU-model
  troubleshooting box) → SSH login → native message-passing payload
  with priority inheritance → kernel trace capture/decode → health
  report. Distinct from the competitor's WSL2/kernel-trace tutorial:
  the spine is the tooling workflow, trace is step 6 of 7. Linked
  from README Roadmap. Authored during the submission period
  (8 Dec), as the bonus requires.
- **Fresh proof run 8 Dec 2026 (~12:02 WIB)**: QEMU had vanished from
  the VM (system packages are ephemeral across VM replacement) and
  was restored (8.2.2) before the run. Full `./qnx-forge run` exited
  0, report overall **PASS**, boot-to-banner 8.0 s, banner
  `QNX noname 8.0.0 2026/10/30-09:10:05EDT x86pc x86_64`, 6/6 SSH
  checks PASS, workload 1,900 messages 0 errors (64 B avg 51.3 µs,
  1 KiB avg 42.5 µs this run — TCG jitter vs the README table),
  server effective prio 21, kernel trace 1,231,573 bytes captured.
- **Independent QA cold-read** of the codelab against code/repo:
  technical core PASS (commands, flags, numbers, paths all traced to
  PROGRESS/README/artifacts); beginner-executability fixes applied
  same day (Haswell repro needs `--no-ssh-test` or it hangs 300 s,
  workload checkpoint wording, priority-30 exercise labels, manual
  SSH command + host-key options, exact mkqnximage/tracelogger
  flags, report has 13 PASS rows but no "13 of 13" badge, keypair
  both-halves prerequisite, SDP install pointer, aarch64/hardware
  transfer wording).
- **Remaining for publish (12 Dec)**: insert the real clone URL in
  CODELAB.md Step 0 once the public repo exists (placeholder until
  push), then the codelab URL for the Devpost bonus field is the
  repo's CODELAB.md page (or GitHub Pages if preferred).

## Phase 3 — DONE and verified end-to-end (flagship workload + kernel trace + polish)

- **Flagship workload** (`payload/msgpass.c`): a QNX-native
  client/server pair using the microkernel IPC primitives —
  `ChannelCreate` / `ConnectAttach` / `MsgSend` / `MsgReceive` /
  `MsgReply`. The client times synchronous round trips with
  `ClockCycles()`; every reply carries an FNV-1a checksum of the
  payload that the client verifies. Two phases per run: 64 B × 1,500
  and 1 KiB × 400 = **1,900 messages, 0 errors** in every proof run.
  The server thread's base priority is 10, the client's is 21, and
  the server reports its effective priority from inside the
  receive/reply window: **21 — priority inheritance, measured**.
  Cross-compiled with qcc at run time, copied to the guest over the
  SSH runner, executed on target; stats are parsed into
  `out/ssh-results.json` (`workload` key) and rendered in
  `out/report.html` as a dedicated latency table (min/avg/p50/p95/
  p99/max per phase).
- **Kernel trace — captured and decoded.** The stock image boots the
  instrumented kernel (`procnto-smp-instr`) and ships `tracelogger`,
  so no image changes were needed. While the workload runs, the
  runner captures an 8-second wide-event trace in the guest
  (`tracelogger -s 8 -S 8M -F 1 -w`, kernel-call class filtered out),
  fetches `trace.kev` back over SSH, and the report decodes it on the
  host with the SDP's `traceprinter` into a busiest-threads table
  (pid:tid, process name from `PROCCREATE_NAME` events, priorities
  seen, event count, share). Final proof run: **1,149,589 bytes,
  ~40k events decoded**; the two busiest threads in the whole system
  are the workload's own client (8,469 events) and server
  (4,134) — and the server thread's trace record shows priorities
  **10 and 21**, independently corroborating the inheritance the
  workload itself reported. Full decode kept as `out/trace.txt`.
- **Polish**: README rewritten to submission quality — pipeline
  description, the workload with a measured results table, "What the
  report proves", and the phase-2 sshd/OpenSSL/TCG diagnosis written
  up as a Troubleshooting section with the CPU-model matrix.
  `DEMO-SCRIPT.md` added: a timed (2:45) shot-by-shot script for the
  <3-minute demo video, with pre-roll checklist and fallbacks —
  recordable on 11 Dec with no further planning. CLI `--help` epilog
  and docstring updated to match.
- **Final proof run (30 Nov 2026, ~19:52 WIB)**: full
  `./qnx-forge run` exited 0, **overall report PASS, all 13 check
  rows PASS** (7 serial-log + 6 SSH, incl. the flagship workload).
  Boot-to-banner 8.0 s (TCG, IvyBridge). Workload this run: 64 B —
  min 22.5 / avg 33.5 / p50 27.6 / p95 62.7 / p99 160.7 / max 712.4
  µs; 1 KiB — min 28.5 / avg 34.1 / p50 32.2 / p95 48.9 / p99 89.9 /
  max 130.2 µs; 1,900 messages, 0 errors, server effective prio 21.
  (Numbers jitter a few µs between runs under TCG; the README table
  cites an earlier proof run — both are real captured output.)

## Phase 2 — DONE and verified end-to-end (networking + sshd + SSH runner)

- **Guest networking**: `cmd_boot()` now attaches
  `-netdev user,id=net0,hostfwd=tcp::2222-:22` + `-device virtio-net-pci`.
  The guest's stock scripts (`io-sock -d vtnet_pci`, `if_up`, `dhcpcd`)
  do the rest — no image rebuild was needed. Guest-side proof over SSH:
  `vtnet0 ... inet 10.0.2.15 netmask 0xffffff00 ... status: active`.
  The phase-1 failure lines (`if_up: tries exhausted`,
  `no valid interfaces found`) are gone from the serial log.
- **sshd crash — ROOT CAUSE FOUND.** The stock sshd (OpenSSH 10.4 /
  OpenSSL 3.0.22) segfaulted during startup init, after config parse,
  before serving: `sshd -t` alone reproduced it (rc=139), and a core was
  left in `/data/var/dumper/sshd.core`. Ruled out by inspection: the
  privsep dir `/data/var/chroot/sshd` exists in the data filesystem, the
  privsep user exists, host keys are pre-generated, and all config paths
  (SshdSessionPath/SshdAuthPath) match the installed binaries.
  Two independent proofs pin it on OpenSSL's CPU-feature paths under
  QEMU TCG emulation:
  1. `OPENSSL_ia32cap=0 sshd -t` exits 0, and a daemon launched with
     that env served a real SSH login end-to-end.
  2. A CPU-model matrix (QEMU 8.2.2, same image): qemu64 / Nehalem /
     SandyBridge never boot the kernel; **IvyBridge boots and sshd
     survives**; Haswell and Skylake-Client boot but sshd memory-faults;
     `max` (phase 1) crashes the same way. The fault tracks the
     AVX2-era feature set, not the guest configuration.
  **Fix shipped**: `pick_cpu()` in the CLI — `max` when /dev/kvm exists
  (real CPU, no emulation artifact), `IvyBridge` under TCG, `--cpu`
  overrides. The guest image stays 100% stock.
- **SSH test-runner**: `boot`/`run` keep the VM up after the banner, poll
  sshd on the forwarded port, then run and record: SSH login (root, key
  auth), `uname -a`, `ifconfig vtnet0` (DHCP address), `pidin`, and the
  QNX-native payload (`payload/hello_qnx.c`, cross-compiled with qcc at
  run time, copied to the guest over SSH, executed there). Results land
  in `out/ssh-results.json` and are folded into `out/report.html` as
  "SSH: …" rows plus an "SSH session output" section; a successful login
  also flips the serial-log sshd row to PASS. `--no-ssh-test` restores
  the phase-1 stop-at-the-banner behaviour.
- **Proof run (30 Nov 2026, ~19:41 WIB)**: full `./qnx-forge run`
  exited 0, **overall report PASS with no warnings** — all 12 check rows
  PASS. Boot-to-banner 8.0 s (TCG, IvyBridge). Captured payload output:
  `QNX_FORGE_PAYLOAD_OK / sysname=QNX nodename=noname release=8.0.0
  version=2026/10/30-09:10:05EDT machine=x86pc / pid=802837 uid=0`.
  Serial log contains zero `Memory fault` lines.

## Phase 1 — DONE and verified end-to-end

- **Scaffold**: public-repo-ready layout in `~/workspace/qnx/qnx-forge/`
  (README.md, MIT LICENSE, .gitignore, local git repo, first commit `63fa3c4`).
  Nothing pushed anywhere; no remote created.
- **Core CLI** (`./qnx-forge`, single-file Python 3, stdlib only) with
  subcommands `run` (default), `check`, `build`, `boot`, `report`:
  - `check` — SDP env (`qnxsdp-env.sh`, QNX_HOST/QNX_TARGET), qcc 12.2.0 with
    x86_64 target, mkqnximage, QEMU, SSH key, KVM presence. **All 11 checks PASS.**
  - `build` — runs `mkqnximage --type=qemu --arch=x86_64 --ssh-ident=...`
    into `work/image/`; reuses the image on later runs (`--rebuild` forces).
    First build: 9 s, IFS 10,930,908 bytes.
  - `boot` — QEMU headless, IFS loaded directly via `-kernel`, disk as IDE,
    `-cpu max`, serial console to `out/serial.log`; polls the log for
    `Startup complete` + the QNX banner, then shuts the VM down cleanly.
  - `report` — parses the serial log into `out/report.html` (overall result,
    banner, boot time, per-service checks, full log) + `out/boot-meta.json`.

- **Proof run (30 Nov 2026, ~19:20 WIB)**: full `./qnx-forge run` exited 0.
  Serial log ends with `Startup complete` and the real banner
  `QNX noname 8.0.0 2026/10/30-09:10:05EDT x86pc x86_64`
  (the date is the procnto build stamp, expected). Boot-to-banner: **26 s**
  under TCG emulation — much faster than feared. Report overall: **PASS**.

## Known issues surfaced by the report (WARN, not FAIL)

- None open after phase 2. (Phase 1's two warnings — sshd startup crash
  and no guest networking — are both fixed and verified; see Phase 2.)

## Stubbed / not yet built

- Screenshots for the README (frames from the demo video can serve).

## Next steps (submission path)

1. ~~**8 Dec** — codelab~~ DONE (see above).
2. ~~**11 Dec** — demo video~~ DONE: 124.47 s (2:04), 1920×1080,
   English narration + burned captions, 7 shots per DEMO-SCRIPT.md,
   built from a fresh 11 Dec proof run (QEMU had vanished again,
   restored 8.2.2; run PASS, boot 8 s, 13/13 checks, 1,900 messages
   0 errors, 64 B avg 32.4 µs, trace 1,284,085 bytes / 44,011 events).
   File: `~/workspace/goals/qnx-global-hackathon-qnx-forge/files/qnx-forge-demo.mp4`
   (build script + audio in `demo-work/`, gitignored). Independent QA
   PASS — every on-screen number matches `out/report.html`; wording
   corrected vs script where the fresh run differed ("builds or
   reuses"; msgpass threads rank 1 and 3, so "among the busiest").
   Still to do at submit time: upload to public YouTube for the
   Devpost video link (no copyrighted music used).
3. **12 Dec** — final repo pass: push the fresh public repo (MIT
   license detectable in About), cold-read the build/run
   instructions, draft the Devpost submission (Developer Tooling
   category; codelab URL in the bonus field; point reviewers at
   `payload/msgpass.c`, the report, and the trace evidence).
4. **13 Dec** — submit on Devpost (hard deadline 15 Dec 14:00 ET).

## Blockers

- None. No credentials were needed or used (SDP was already installed
  and activated; the guest uses the host's existing SSH keypair).
