/* QNX Forge flagship workload: native microkernel message passing.
 *
 * Cross-compiled on the host with qcc (gcc_ntox86_64), copied to the
 * running QNX 8.0 target over SSH by the qnx-forge test-runner, and
 * executed there.
 *
 * A server thread owns a channel (ChannelCreate) and answers requests
 * (MsgReceive/MsgReply); a client thread connects (ConnectAttach) and
 * times synchronous MsgSend round trips. This is QNX's native IPC —
 * the microkernel copies the message, blocks the sender, and applies
 * priority inheritance to the receiver — not a socket or a pipe.
 *
 * The server thread's base priority (10) is deliberately LOWER than
 * the client's (21). QNX message passing applies priority inheritance:
 * while the server handles a message it runs at the sender's priority,
 * so the reply reports the server's effective priority as observed
 * inside the receive/reply window — watch it read 21, not 10.
 * Latency is measured with ClockCycles() and converted with the
 * syspage cycles-per-second rate.
 *
 * Output is machine-parseable; the host tool folds the phase lines
 * into the HTML health report:
 *
 *   QNX_FORGE_MSGPASS_OK
 *   workload=msgpass server_base_prio=10 client_prio=21
 *   phase msg_bytes=64 iterations=1500 errors=0 min_us=.. avg_us=.. ...
 *   total_messages=1900 total_errors=0 server_effective_prio=21
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include <stdint.h>
#include <unistd.h>
#include <pthread.h>
#include <sched.h>
#include <sys/neutrino.h>
#include <sys/syspage.h>

#define KIND_DATA 0u
#define KIND_QUIT 1u

#define MAX_PAYLOAD 1024

struct request {
    uint32_t kind;
    uint32_t seq;
    uint32_t payload_len;
    uint32_t checksum;          /* client's checksum of payload[] */
    uint8_t  payload[MAX_PAYLOAD];
};

struct reply {
    uint32_t checksum;          /* server's checksum of the payload */
    int32_t  server_prio;       /* server's effective priority on receipt */
};

static int g_chid = -1;

/* The calling thread's current (effective) scheduling priority. */
static int my_effective_prio(void)
{
    struct sched_param p;
    if (SchedGet(0, 0, &p) == -1)
        return -1;
    return p.sched_priority;
}

static uint32_t checksum_of(const uint8_t *p, uint32_t n)
{
    uint32_t h = 2166136261u;   /* FNV-1a */
    uint32_t i;
    for (i = 0; i < n; i++) {
        h ^= p[i];
        h *= 16777619u;
    }
    return h;
}

static void *server_main(void *arg)
{
    (void)arg;
    g_chid = ChannelCreate(0);
    if (g_chid == -1) {
        perror("ChannelCreate");
        return NULL;
    }
    for (;;) {
        struct request req;
        struct reply rep;
        int rcvid = MsgReceive(g_chid, &req, sizeof(req), NULL);
        if (rcvid == -1) {
            perror("MsgReceive");
            break;
        }
        if (req.kind == KIND_QUIT) {
            rep.checksum = 0;
            rep.server_prio = my_effective_prio();
            MsgReply(rcvid, 0, &rep, sizeof(rep));
            break;
        }
        rep.checksum = checksum_of(req.payload, req.payload_len);
        rep.server_prio = my_effective_prio();
        if (MsgReply(rcvid, 0, &rep, sizeof(rep)) == -1) {
            perror("MsgReply");
            break;
        }
    }
    ChannelDestroy(g_chid);
    return NULL;
}

static int cmp_u64(const void *a, const void *b)
{
    uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
    return (x > y) - (x < y);
}

static double cycles_to_us(uint64_t cycles, uint64_t cps)
{
    return (double)cycles * 1.0e6 / (double)cps;
}

/* Run one timed phase; returns the number of failed round trips. */
static int run_phase(int coid, uint32_t payload_len, int iterations,
                     int warmup, uint64_t cps, int *server_prio_seen)
{
    struct request req;
    struct reply rep;
    uint64_t *samples;
    int i, errors = 0;

    samples = malloc(sizeof(uint64_t) * (size_t)iterations);
    if (samples == NULL) {
        perror("malloc");
        return iterations;
    }
    memset(&req, 0, sizeof(req));
    req.kind = KIND_DATA;
    req.payload_len = payload_len;
    for (i = 0; i < (int)payload_len; i++)
        req.payload[i] = (uint8_t)(i * 31u + payload_len);

    for (i = 0; i < warmup + iterations; i++) {
        uint64_t t0, t1;
        int status;
        req.seq = (uint32_t)i;
        req.checksum = checksum_of(req.payload, payload_len);
        t0 = ClockCycles();
        status = MsgSend(coid, &req,
                         (int)(offsetof(struct request, payload) +
                               payload_len),
                         &rep, sizeof(rep));
        t1 = ClockCycles();
        if (status == -1 || rep.checksum != req.checksum) {
            errors++;
            continue;
        }
        if (i >= warmup) {
            samples[i - warmup] = t1 - t0;
            *server_prio_seen = rep.server_prio;
        }
    }
    if (errors == 0) {
        uint64_t sum = 0;
        int j;
        qsort(samples, (size_t)iterations, sizeof(uint64_t), cmp_u64);
        for (j = 0; j < iterations; j++)
            sum += samples[j];
        printf("phase msg_bytes=%u iterations=%d errors=0 "
               "min_us=%.1f avg_us=%.1f p50_us=%.1f p95_us=%.1f "
               "p99_us=%.1f max_us=%.1f\n",
               payload_len, iterations,
               cycles_to_us(samples[0], cps),
               cycles_to_us(sum / (uint64_t)iterations, cps),
               cycles_to_us(samples[iterations / 2], cps),
               cycles_to_us(samples[(iterations * 95) / 100], cps),
               cycles_to_us(samples[(iterations * 99) / 100], cps),
               cycles_to_us(samples[iterations - 1], cps));
    } else {
        printf("phase msg_bytes=%u iterations=%d errors=%d\n",
               payload_len, iterations, errors);
    }
    free(samples);
    return errors;
}

int main(void)
{
    pthread_attr_t attr;
    struct sched_param sp;
    pthread_t server_tid;
    int coid, total_errors = 0, total_messages = 0;
    int server_prio_seen = -1;
    uint64_t cps;
    struct request req;
    struct reply rep;

    cps = SYSPAGE_ENTRY(qtime)->cycles_per_sec;
    if (cps == 0) {
        fprintf(stderr, "cycles_per_sec is 0\n");
        return 1;
    }

    /* Server thread: base priority 10 (SCHED_FIFO) — deliberately
     * below the client's, so priority inheritance is observable. */
    pthread_attr_init(&attr);
    pthread_attr_setinheritsched(&attr, PTHREAD_EXPLICIT_SCHED);
    pthread_attr_setschedpolicy(&attr, SCHED_FIFO);
    memset(&sp, 0, sizeof(sp));
    sp.sched_priority = 10;
    pthread_attr_setschedparam(&attr, &sp);
    if (pthread_create(&server_tid, &attr, server_main, NULL) != 0) {
        perror("pthread_create(server)");
        return 1;
    }
    pthread_attr_destroy(&attr);
    while (g_chid == -1)   /* wait for the server to publish its channel */
        delay(1);

    /* Client (this thread): priority 21, the high-priority requester. */
    memset(&sp, 0, sizeof(sp));
    sp.sched_priority = 21;
    pthread_setschedparam(pthread_self(), SCHED_FIFO, &sp);

    coid = ConnectAttach(0, getpid(), g_chid, _NTO_SIDE_CHANNEL, 0);
    if (coid == -1) {
        perror("ConnectAttach");
        return 1;
    }

    printf("workload=msgpass server_base_prio=10 client_prio=21\n");
    total_errors += run_phase(coid, 64, 1500, 100, cps,
                              &server_prio_seen);
    total_messages += 1500;
    total_errors += run_phase(coid, 1024, 400, 50, cps,
                              &server_prio_seen);
    total_messages += 400;

    /* Ask the server to exit, cleanly. */
    memset(&req, 0, sizeof(req));
    req.kind = KIND_QUIT;
    MsgSend(coid, &req, (int)offsetof(struct request, payload),
            &rep, sizeof(rep));
    ConnectDetach(coid);
    pthread_join(server_tid, NULL);

    printf("total_messages=%d total_errors=%d "
           "server_effective_prio=%d\n",
           total_messages, total_errors, server_prio_seen);
    if (total_errors == 0)
        printf("QNX_FORGE_MSGPASS_OK\n");
    fflush(stdout);
    return total_errors == 0 ? 0 : 1;
}
