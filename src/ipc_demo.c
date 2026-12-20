#define _GNU_SOURCE
#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static void receive(int fd, const char *label)
{
    char buf[64] = {0};
    if (read(fd, buf, sizeof buf - 1) > 0)
        printf("%s received: %s\n", label, buf);
    else
        perror("read");
    fflush(stdout);
}

static void transmit(int fd, const char *text, size_t len)
{
    if (write(fd, text, len) != (ssize_t)len)
        perror("write");
}

int main(void)
{
    /* 1. Unnamed pipe between parent and child */
    int p[2];
    if (pipe(p)) {
        perror("pipe");
        return 1;
    }
    pid_t child = fork();
    if (child < 0) {
        perror("fork");
        return 1;
    }
    if (child == 0) {
        close(p[1]);
        receive(p[0], "Unnamed-pipe child");
        _exit(0);
    }
    close(p[0]);
    transmit(p[1], "hello from parent", 18);
    close(p[1]);
    waitpid(child, NULL, 0);

    /* 2. Named pipe (FIFO) */
    const char *path = "/tmp/retailos-demo.fifo";
    unlink(path);
    if (mkfifo(path, 0600)) {
        perror("mkfifo");
        return 1;
    }
    pid_t reader = fork();
    if (reader < 0) {
        perror("fork");
        return 1;
    }
    if (reader == 0) {
        int fd = open(path, O_RDONLY);
        receive(fd, "FIFO reader");
        close(fd);
        _exit(0);
    }
    int fd = open(path, O_WRONLY);
    transmit(fd, "hello through FIFO", 19);
    close(fd);
    waitpid(reader, NULL, 0);
    unlink(path);
    puts("Fork + unnamed pipe + named FIFO demo complete.");
    return 0;
}
