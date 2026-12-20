#ifndef IPC_H
#define IPC_H

/* Message shared by the website (sender) and the server (receiver) */
#define QUEUE_PATH "/etc"
#define QUEUE_ID 'R'

struct order_msg {
    long type;
    char text[160];
};

void audit(const char *s);

#endif
