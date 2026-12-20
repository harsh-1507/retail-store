#include "common.h"
#include "http.h"
#include "auth.h"
#include "ui.h"
#include "shop.h"
#include "admin.h"
#include "actions.h"

char formbody[BODY], token[65], user[32], role[12];
MYSQL *db;
int must_change;

int main(void)
{
    char *method = getenv("REQUEST_METHOD"), *len = getenv("CONTENT_LENGTH");
    if (method && !strcmp(method, "POST")) {
        int n = len ? atoi(len) : 0;
        if (n > 0 && n < BODY) {
            if (fread(formbody, 1, n, stdin) != (size_t)n)
                formbody[0] = 0;
        }
    } else if (getenv("QUERY_STRING"))
        snprintf(formbody, sizeof formbody, "%s", getenv("QUERY_STRING"));
    db = mysql_init(NULL);
    if (!db ||
        !mysql_real_connect(db, getenv("RETAIL_DB_HOST") ? getenv("RETAIL_DB_HOST") : "localhost",
                            getenv("RETAIL_DB_USER") ? getenv("RETAIL_DB_USER") : "retail_app",
                            getenv("RETAIL_DB_PASSWORD") ? getenv("RETAIL_DB_PASSWORD")
                                                         : "change_this_password",
                            "retail_store", 0, NULL, 0)) {
        puts("Status: 503 Service Unavailable\r\nContent-Type: text/plain\r\n\r\nMySQL "
             "unavailable. Run make database and check the password in apache/retailos.conf.");
        return 0;
    }
    mysql_set_character_set(db, "utf8mb4");
    get_identity();
    char act[32];
    field("action", act, sizeof act);
    if (method && !strcmp(method, "POST")) {
        action();
        mysql_close(db);
        return 0;
    }
    if (must_change && strcmp(act, "password") && strcmp(act, "logout")) {
        redirect("/cgi-bin/retail.cgi?action=password&msg=firstlogin");   /* nothing else until it is changed */
        mysql_close(db);
        return 0;
    }
    if (!strcmp(act, "login") || !strcmp(act, "register")) {
        login_register(act);
        mysql_close(db);
        return 0;
    }
    page("RetailOS");
    if (!strcmp(act, "cart")) {
        if (!*user)
            out("<section class=card>Sign in to use your cart.</section>");
        else
            show_cart();
    } else if (!strcmp(act, "logout")) {
        out("<section class='card auth'><h2>Log out?</h2><form method=post><input type=hidden "
            "name=action value=logout><button>Logout</button></form></section>");
    } else if (!strcmp(act, "orders")) {
        if (!*user)
            out("<section class=card>Sign in to view orders.</section>");
        else
            orders();
    } else if (!strcmp(act, "wallet")) {
        if (!strcmp(role, "CUSTOMER"))
            wallet();
        else
            out("<p>Login as a customer to use the wallet.</p>");
    } else if (!strcmp(act, "admin")) {
        admin();
    } else if (!strcmp(act, "password")) {
        password_page();
    } else if (!strcmp(act, "delete")) {
        delete_page();
    } else
        products();
    endpage();
    mysql_close(db);
    return 0;
}
