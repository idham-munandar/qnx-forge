/* QNX Forge test payload.
 *
 * Cross-compiled on the host with qcc (gcc_ntox86_64), copied to the
 * running QNX 8.0 target over SSH by the qnx-forge test-runner, and
 * executed there. Prints a marker line the host tool greps for, plus
 * basic facts about the target it is running on.
 */
#include <stdio.h>
#include <unistd.h>
#include <sys/utsname.h>

int main(void)
{
    struct utsname u;

    if (uname(&u) != 0) {
        perror("uname");
        return 1;
    }
    printf("QNX_FORGE_PAYLOAD_OK\n");
    printf("sysname=%s nodename=%s release=%s version=%s machine=%s\n",
           u.sysname, u.nodename, u.release, u.version, u.machine);
    printf("pid=%d uid=%d\n", (int)getpid(), (int)getuid());
    return 0;
}
