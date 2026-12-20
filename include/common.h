#ifndef COMMON_H
#define COMMON_H

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <mysql/mysql.h>
#include <crypt.h>
#include <pthread.h>
#include <semaphore.h>
#include <sys/msg.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <ctype.h>

#define BODY 8192

/* Data of the current request (defined in main.c) */
extern char formbody[BODY], token[65], user[32], role[12];
extern MYSQL *db;
extern int must_change;   /* 1 = admin still uses the default password and must change it */

#endif
