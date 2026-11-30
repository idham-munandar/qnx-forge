# QNX Forge — Progress

Last updated: 30 Nov 2026 (phase 1 built a day early, ahead of the 1–6 Dec window).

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

1. **sshd crashes at guest startup** — serial log shows `Starting sshd` then
   `Memory fault (core dumped)`. Same behaviour as the 30 Nov gate test, so
   it is a property of the stock mkqnximage image in this QEMU profile, not
   of our tooling. Blocks the phase-2 SSH test-runner until fixed.
2. **No guest networking** — the boot profile attaches no virtio-net device,
   so the guest reports `no valid interfaces found`. mkqnximage's own
   runimage uses bridge networking (needs a host bridge + privileges);
   QEMU user-mode networking (`-netdev user` + virtio-net-pci, with SSH
   host-forwarding) is the planned rootless alternative.

## Stubbed / not yet built

- In-guest smoke tests over SSH (needs issues 1+2 resolved first).
- QNX-native test payload (message-passing / priority workload cross-compiled
  with qcc, baked into the image) — the flagship demo content.
- Kernel trace capture + thread/priority table in the report.
- `--help` polish, examples directory, screenshots for the README.
- Codelab (separate deliverable, planned 8 Dec) and demo video (11 Dec).

## Next steps (build window 1–6 Dec)

1. Fix guest networking via QEMU user-mode netdev; verify `vtnet0` comes up.
2. Debug the sshd startup crash (try pregen host keys / config variants in
   the mkqnximage local options); fall back to serial-console test execution
   if sshd stays broken.
3. Add the SSH test-runner step to the CLI + fold results into the report.
4. Write the QNX-native C workload (MsgSend/MsgReceive + priorities),
   cross-compile with qcc, bake into the image.
5. Freeze features 6 Dec; codelab 8 Dec; video 11 Dec; submit 13 Dec.

## Blockers

- None for phase 1. No credentials were needed or used in this phase
  (SDP was already installed and activated).
