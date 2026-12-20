/* Retail Store server.
 * Receiver thread (main): reads order events from a System V message queue.
 * Writer thread: saves them to an audit log under an fcntl file lock.
 * The threads share a ring buffer guarded by semaphores (producer-consumer). */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <semaphore.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/msg.h>
#include <time.h>
#include <unistd.h>
#include "ipc.h"

#define SLOTS 16

static char ring[SLOTS][160];
static int head, tail;
static sem_t free_slots, used_slots;
static volatile sig_atomic_t running = 1;

static void stop(int sig)
{
    (void)sig;
    running = 0;
}

static void push(const char *text)
{
    while (sem_wait(&free_slots) < 0 && errno == EINTR)
        ;
    snprintf(ring[head], sizeof ring[head], "%s", text);
    head = (head + 1) % SLOTS;
    sem_post(&used_slots);
}

static void write_log(FILE *log, const char *text)
{
    struct flock lock = {.l_type = F_WRLCK, .l_whence = SEEK_SET};
    time_t now = time(NULL);
    char when[32];
    strftime(when, sizeof when, "%Y-%m-%d %H:%M:%S", localtime(&now));
    fcntl(fileno(log), F_SETLKW, &lock);
    fprintf(log, "%s %s\n", when, text);
    fflush(log);
    lock.l_type = F_UNLCK;
    fcntl(fileno(log), F_SETLK, &lock);
    printf("%s %s\n", when, text);
    fflush(stdout);
}

/* An empty string tells the writer to finish. */
static void *writer(void *arg)
{
    FILE *log = arg;
    for (;;) {
        while (sem_wait(&used_slots) < 0 && errno == EINTR)
            ;
        char text[160];
        memcpy(text, ring[tail], sizeof text);
        tail = (tail + 1) % SLOTS;
        sem_post(&free_slots);
        if (!*text)
            return NULL;
        write_log(log, text);
    }
}

int main(void)
{
    int queue = msgget(ftok(QUEUE_PATH, QUEUE_ID), IPC_CREAT | 0600);
    if (queue < 0) {
        perror("msgget");
        return 1;
    }
    FILE *log = fopen("/tmp/retailos-audit.log", "a");
    if (!log) {
        perror("audit log");
        return 1;
    }
    sem_init(&free_slots, 0, SLOTS);
    sem_init(&used_slots, 0, 0);

    /* Block signals while creating the writer, so only this thread gets them. */
    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, SIGINT);
    sigaddset(&set, SIGTERM);
    pthread_sigmask(SIG_BLOCK, &set, NULL);
    pthread_t thread;
    if (pthread_create(&thread, NULL, writer, log) != 0) {
        fputs("cannot start writer thread\n", stderr);
        return 1;
    }
    struct sigaction sa = {.sa_handler = stop};
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
    pthread_sigmask(SIG_UNBLOCK, &set, NULL);

    puts("Retail Store server running. Press Ctrl+C to stop.");
    puts("Go to the website: http://localhost/cgi-bin/retail.cgi");
    fflush(stdout);
    struct order_msg m;
    while (running) {
        if (msgrcv(queue, &m, sizeof m.text, 0, 0) >= 0) {
            m.text[sizeof m.text - 1] = '\0';
            push(m.text);
        } else if (errno != EINTR) {
            perror("msgrcv");
            break;
        }
    }
    push("");
    pthread_join(thread, NULL);
    fclose(log);
    puts("\nServer stopped.");
    return 0;
}
