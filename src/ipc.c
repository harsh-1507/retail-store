#include <stdio.h>
#include <sys/msg.h>
#include "ipc.h"

void audit(const char *s)
{
    key_t key = ftok(QUEUE_PATH, QUEUE_ID);
    if (key == (key_t)-1)
        return;
    int queue = msgget(key, IPC_CREAT | 0600);
    if (queue < 0)
        return;
    struct order_msg m = {.type = 1};
    snprintf(m.text, sizeof m.text, "%s", s);
    if (msgsnd(queue, &m, sizeof m.text, IPC_NOWAIT) < 0)
        perror("msgsnd");
}
