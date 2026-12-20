#include "common.h"
#include "http.h"
#include "database.h"
#include "auth.h"
#include "ui.h"

static pthread_mutex_t crypt_mutex = PTHREAD_MUTEX_INITIALIZER;

int random_bytes(void *buf, size_t n)
{
    FILE *f = fopen("/dev/urandom", "rb");
    if (!f)
        return 0;
    size_t got = fread(buf, 1, n, f);
    fclose(f);
    return got == n;
}

void hashpw(const char *p, const char *salt, char *out, size_t n)
{
    pthread_mutex_lock(&crypt_mutex);
    char *x = crypt(p, salt);
    snprintf(out, n, "%s", x ? x : "");
    pthread_mutex_unlock(&crypt_mutex);
}

int newhash(const char *p, char *o, size_t n)
{
    unsigned char r[8];
    char salt[16] = "$6$";
    FILE *f = fopen("/dev/urandom", "rb");
    if (!f)
        return 0;
    size_t got = fread(r, 1, 8, f);
    fclose(f);
    if (got != 8)
        return 0;
    for (int i = 0; i < 8; i++)
        salt[3 + i] = "abcdefghijkmnopqrstuvwxyz23456789"[r[i] % 33];
    salt[11] = '$';
    salt[12] = 0;
    hashpw(p, salt, o, n);
    return *o == '$';
}

/* The first-time admin password comes from Apache (RETAIL_ADMIN_PASSWORD), default os_project */
const char *default_admin_password(void)
{
    const char *p = getenv("RETAIL_ADMIN_PASSWORD");
    return p && *p ? p : "os_project";
}

/* 1 while the admin has never set a password of their own (hash is still "!") */
int admin_is_default(void)
{
    int def = 1;
    if (query("SELECT password_hash FROM users WHERE username='admin'")) {
        MYSQL_RES *r = mysql_store_result(db);
        MYSQL_ROW row = r ? mysql_fetch_row(r) : NULL;
        if (row && strcmp(row[0], "!"))
            def = 0;
        if (r)
            mysql_free_result(r);
    }
    return def;
}

int checkpw(const char *eu, const char *p)
{
    char q[256], saved[128] = "", got[128];
    snprintf(q, sizeof q, "SELECT password_hash FROM users WHERE username='%s'", eu);
    if (!query(q))
        return 0;
    MYSQL_RES *r = mysql_store_result(db);
    MYSQL_ROW row = r ? mysql_fetch_row(r) : NULL;
    if (row)
        snprintf(saved, sizeof saved, "%s", row[0]);
    if (r)
        mysql_free_result(r);
    if (!strcmp(saved, "!") && !strcmp(eu, "admin")) {
        return !strcmp(p, default_admin_password());
    }
    if (*saved != '$')
        return 0;
    hashpw(p, saved, got, sizeof got);
    return !strcmp(got, saved);
}

void get_identity(void)
{
    char *c = getenv("HTTP_COOKIE");
    if (!c)
        return;
    char *p = strstr(c, "retail_sid=");
    if (!p)
        return;
    p += 11;
    size_t i = 0;
    while (p[i] && p[i] != ';' && i < 64) {
        token[i] = p[i];
        i++;
    }
    token[i] = 0;
    if (strlen(token) != 64 || strspn(token, "0123456789abcdef") != 64) {
        *token = 0;
        return;
    }
    char q[256];
    snprintf(q, sizeof q,
             "SELECT u.username,u.role FROM sessions s JOIN users u ON u.id=s.user_id WHERE "
             "s.token='%s' AND s.expires_at>NOW()",
             token);
    if (query(q)) {
        MYSQL_RES *r = mysql_store_result(db);
        MYSQL_ROW row = r ? mysql_fetch_row(r) : NULL;
        if (row) {
            snprintf(user, sizeof user, "%s", row[0]);
            snprintf(role, sizeof role, "%s", row[1]);
        }
        if (r)
            mysql_free_result(r);
    }
    if (!strcmp(role, "ADMIN") && admin_is_default())
        must_change = 1;
}

void login_register(const char *act)
{
    char name[32], pass[80], en[96], salt[32] = "$6$", hash[128], q[512];
    field("username", name, sizeof name);
    field("password", pass, sizeof pass);
    if (!*name || !*pass) {
        int reg = !strcmp(act, "register");
        page("account");
        printf("<section class='card auth'><h1>%s</h1><form method=post "
               "action=/cgi-bin/retail.cgi><input type=hidden name=action "
               "value=%s><label>Username<input name=username maxlength=31 "
               "required></label><label>Password<input name=password type=password minlength=%d "
               "required></label>",
               reg ? "Create account" : "Welcome back", act, reg ? 6 : 1);
        if (reg)
            out("<label>Confirm password<input name=password2 type=password required></label>");
        printf("<button>%s</button></form><p>%s</p></section>", reg ? "Register" : "Login",
               reg ? "Have an account? <a href='?action=login'>Login</a>"
                   : "New here? <a href='?action=register'>Create an account</a>");
        endpage();
        return;
    }
    if (!strcmp(act, "register")) {
        char p2[80];
        field("password2", p2, sizeof p2);
        if (strcmp(pass, p2)) {
            redirect("/cgi-bin/retail.cgi?action=register&msg=mismatch");
            return;
        }
        if (!strcasecmp(name, "admin")) {
            redirect("/cgi-bin/retail.cgi?action=register&msg=taken");
            return;
        }
    }
    sqlq(name, en, sizeof en);
    if (!strcmp(act, "register")) {
        char rnd[8];
        if (!random_bytes(rnd, sizeof rnd)) {
            redirect("/cgi-bin/retail.cgi?action=register");
            return;
        }
        for (int i = 0; i < 8; i++)
            salt[3 + i] =
                "abcdefghijkmnopqrstuvwxyzABCDEFGHJKLMNPQRSTUVWXYZ23456789"[(unsigned char)rnd[i] %
                                                                            56];
        salt[11] = '$';
        salt[12] = 0;
        hashpw(pass, salt, hash, sizeof hash);
        snprintf(
            q, sizeof q,
            "INSERT INTO users(username,password_hash,role,balance) VALUES('%s','%s','CUSTOMER',0)",
            en, hash);
        if (query(q))
            redirect("/cgi-bin/retail.cgi?action=login&msg=registered");
        else
            redirect("/cgi-bin/retail.cgi?action=register&msg=taken");
    } else {
        snprintf(q, sizeof q, "SELECT id,password_hash,role FROM users WHERE username='%s'", en);
        MYSQL_RES *r = NULL;
        MYSQL_ROW row = NULL;
        if (query(q)) {
            r = mysql_store_result(db);
            row = r ? mysql_fetch_row(r) : NULL;
        }
        if (row) {
            char uid[24], saved[128], got[128];
            snprintf(uid, sizeof uid, "%s", row[0]);
            snprintf(saved, sizeof saved, "%s", row[1]);
            snprintf(role, sizeof role, "%s", row[2]);
            hashpw(pass, saved, got, sizeof got);
            if (!strcmp(got, saved)) {
                unsigned char rb[32] = {0};
                if (!random_bytes(rb, sizeof rb)) {
                    redirect("/cgi-bin/retail.cgi?action=login");
                    return;
                }
                for (int ti = 0; ti < 32; ti++)
                    sprintf(token + ti * 2, "%02x", rb[ti]);
                token[64] = 0;
                snprintf(q, sizeof q,
                         "INSERT INTO sessions(token,user_id,expires_at) "
                         "VALUES('%s',%s,DATE_ADD(NOW(),INTERVAL 1 DAY))",
                         token, uid);
                if (query(q)) {
                    printf("Set-Cookie: retail_sid=%s; Path=/; HttpOnly; SameSite=Lax\r\n", token);
                    redirect("/cgi-bin/retail.cgi");
                } else
                    redirect("/cgi-bin/retail.cgi?action=login&msg=badlogin");
            } else
                redirect("/cgi-bin/retail.cgi?action=login&msg=badlogin");
        } else
            redirect("/cgi-bin/retail.cgi?action=login&msg=badlogin");
        if (r)
            mysql_free_result(r);
    }
}

void password_page(void)
{
    if (!*user) {
        out("<p class=msg>Login first.</p>");
        return;
    }
    out("<section class='card auth'><h1>Change password</h1>");
    if (must_change) {
        out("<p>Your current password is the default: <b>");
        h(default_admin_password());
        out("</b>. Choose a new one (at least 6 characters, different from the default).</p>");
    }
    out("<form method=post><input type=hidden "
        "name=action value=passwd><label>Current password<input name=old type=password "
        "required></label><label>New password<input name=password type=password minlength=6 "
        "required></label><label>Confirm new password<input name=password2 type=password "
        "minlength=6 required></label><button>Update</button></form></section>");
}

void delete_page(void)
{
    if (!strcmp(role, "CUSTOMER"))
        out("<section class='card auth'><h2>Delete account</h2>"
            "<p>This is permanent. Your wallet balance will be lost.</p>"
            "<form method=post><input type=hidden name=action value=delete_account>"
            "<label>Password<input name=password type=password required></label>"
            "<label>Confirm password<input name=password2 type=password required></label>"
            "<button class=danger>Delete my account</button></form></section>");
    else
        out("<p class=msg>Login as a customer first.</p>");
}
