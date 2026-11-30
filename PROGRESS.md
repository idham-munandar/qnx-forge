# QNX Forge — Progress

Last updated: 30 Nov 2026 (phase 2 completed the same evening as phase 1).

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

- QNX-native flagship workload (message-passing / priority demo
  cross-compiled with qcc, baked into the image) — phase 3 content; the
  phase-2 payload is a uname/pid smoke test only.
- Kernel trace capture + thread/priority table in the report.
- `--help` polish, examples directory, screenshots for the README.
- Codelab (separate deliverable, planned 8 Dec) and demo video (11 Dec).

## Next steps (phase 3, build window 1–6 Dec)

1. Write the QNX-native C workload (MsgSend/MsgReceive + priorities),
   cross-compile with qcc, run it via the SSH test-runner (or bake into
   the image) and fold its results into the report.
2. Demo polish: README screenshots, example session output, `--help`
   text review.
3. Devpost prep: project description, demo script, repo hygiene.
4. Freeze features 6 Dec; codelab 8 Dec; video 11 Dec; submit 13 Dec.

## Blockers

- None. No credentials were needed or used (SDP was already installed
  and activated; the guest uses the host's existing SSH keypair).
