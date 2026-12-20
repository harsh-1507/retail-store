#ifndef AUTH_H
#define AUTH_H

#include "common.h"

void hashpw(const char *p, const char *salt, char *out, size_t n);
void get_identity(void);
int admin_is_default(void);
const char *default_admin_password(void);
int random_bytes(void *buf, size_t n);
int newhash(const char *p, char *o, size_t n);
int checkpw(const char *eu, const char *p);
void login_register(const char *act);
void password_page(void);
void delete_page(void);

#endif
