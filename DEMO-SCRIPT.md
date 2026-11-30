# QNX Forge — Demo Video Script (< 3 minutes)

Target length: **2:45**. Hard cap: 3:00 (judges are not required to
watch beyond 3:00). Record at 1080p, terminal font ≥ 16 pt, window
~120×36. Narration lines below are verbatim suggestions; keep the
pace brisk and let the terminal do the talking.

## Pre-roll checklist (do these before pressing record)

- [ ] Fresh terminal in the project root (`~/workspace/qnx/qnx-forge`)
- [ ] One warm-up `./qnx-forge run` completed (image built and reused;
      the recorded run must not pay the one-time image-build cost)
- [ ] `out/report.html` from the warm-up closed; browser open on a
      blank tab, ready to open the new report
- [ ] README.md open in a second tab/window, scrolled to the top
- [ ] Notifications off, no other windows, screen recording at 1080p
- [ ] No music, or royalty-free only (submission rules: no copyrighted
      music without permission)

## Shot list

### Shot 1 — The problem (0:00–0:12)
**Screen:** README title at the top of the project page.
**Say:** "Thirty thousand developers downloaded a QNX 8.0 licence —
and most have no board to run it on. QNX Forge turns any Linux laptop
into a QNX lab, with one command."

### Shot 2 — One command (0:12–0:30)
**Screen:** Terminal. Type slowly, then Enter:
```console
$ ./qnx-forge
```
The environment checks scroll by — 11 PASS lines (SDP, qcc 12.2.0,
mkqnximage, QEMU…).
**Say:** "It checks the SDP install first — compiler, image builder,
QEMU — so a broken setup fails here, in seconds, with a reason."

### Shot 3 — Boot (0:30–0:50)
**Screen:** Terminal: image reused, QEMU launches, then
`BOOT SUCCESS in 8s` with the banner
`QNX noname 8.0.0 ... x86pc x86_64`.
**Say:** "It builds a stock QNX 8.0 image with mkqnximage, boots it
headlessly in QEMU, and reads the login banner straight off the
serial console. That's a real QNX 8.0 target — no hardware."

### Shot 4 — Tests over SSH (0:50–1:15)
**Screen:** Terminal: the SSH PASS lines land one by one — login,
`uname -a`, vtnet0 with DHCP address 10.0.2.15, `pidin`, smoke
payload.
**Say:** "Then it logs in over SSH and tests the target like a user
would: network up, process table alive, and a test binary —
cross-compiled with qcc on the host, executed on the target."

### Shot 5 — The flagship workload (1:15–1:45)
**Screen:** Terminal: the line
`Flagship workload: native message passing (MsgSend/MsgReply) — 1,900
round trips · 64 B avg ~33 µs · server effective prio 21 (base 10 —
priority inheritance)`, then `kernel trace captured`.
**Say:** "The flagship test is QNX's signature technology: native
message passing. A client times nineteen hundred MsgSend round trips
against a server thread — every reply checksummed. And watch the
priorities: the server's base priority is 10, the client's is 21 —
the server answered at 21. That's priority inheritance, measured,
not asserted. A kernel trace is captured while it runs."

### Shot 6 — The report (1:45–2:25)
**Screen:** Browser: open `out/report.html`. Slow scroll: overall
**PASS** badge → the 13-row checks table (all PASS) → the workload
latency table → the kernel-trace table, where the top two threads
are `msgpass` itself, the server thread showing priorities **10, 21**.
**Say:** "Everything lands in one health report: boot proof, every
check, the latency table — and the kernel trace decoded. The two
busiest threads in the whole system are the workload's, and the
trace independently shows the server running at the client's
priority. Two witnesses, same story."

### Shot 7 — The finding + close (2:25–2:45)
**Screen:** README, Troubleshooting section: the CPU-model matrix
(IvyBridge ✓/✓, Haswell ✓/✗).
**Say:** "One hard-won detail: under QEMU emulation, the stock sshd
crashes on modern virtual CPUs — OpenSSL's CPU-feature paths, not
your image. QNX Forge picks a CPU model that keeps it alive, and the
README documents the full diagnosis. QNX Forge: zero to a tested
QNX 8.0 target, one command. MIT-licensed — link below."

## Fallbacks

- **Live run stalls on camera** (TCG is usually ~35 s end to end, but
  a loaded host can stretch it): cut at Shot 3 to the warm-up run's
  `out/` artifacts and narrate Shots 4–6 over the report — the report
  is self-contained proof.
- **Run exceeds plan:** trim Shot 4 first (the SSH lines can scroll
  under narration), never Shots 5–6 — the workload and the trace
  table are the differentiators.
- **Numbers differ slightly run to run** (TCG jitter): the script
  says "~33 µs" and "nineteen hundred" — both stay true.
