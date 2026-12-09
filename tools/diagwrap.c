/* Diagnostic wrapper for N57 child processes (car test only).
   Installed as n57-render / n57-collect; the real binary is <argv0>.real.
   Logs args and stderr/stdout to /mnt/hbdebug/cicfw/logs/<name>.log.
   execv preserves the supervisor PID relationship and signal/exit semantics. */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    char real[512], logp[256];
    const char *name = strrchr(argv[0], '/');
    int fd, i;
    time_t now = time(0);
    name = name ? name + 1 : argv[0];
    (void)argc;
    snprintf(real, sizeof real, "%s.real", argv[0]);
    mkdir("/mnt/hbdebug/cicfw/logs", 0777);
    snprintf(logp, sizeof logp, "/mnt/hbdebug/cicfw/logs/%s.log", name);
    fd = open(logp, O_WRONLY | O_CREAT | O_APPEND, 0666);
    if (fd >= 0) { dup2(fd, 1); dup2(fd, 2); if (fd > 2) close(fd); }
    printf("=== %s start t=%ld pid=%d\n", name, (long)now, (int)getpid());
    for (i = 0; argv[i]; i++) printf(" argv[%d]=%s\n", i, argv[i]);
    fflush(stdout);
    argv[0] = real;
    execv(real, argv);
    printf("EXEC_FAIL errno=%d %s\n", errno, strerror(errno));
    fflush(stdout);
    return 127;
}
