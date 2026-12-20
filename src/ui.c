#include "common.h"
#include "http.h"
#include "database.h"
#include "ui.h"

void out(const char *s)
{
    fputs(s, stdout);
}

void h(const char *s)
{
    for (; *s; s++) {
        if (*s == '&')
            out("&amp;");
        else if (*s == '<')
            out("&lt;");
        else if (*s == '>')
            out("&gt;");
        else if (*s == '\"')
            out("&quot;");
        else if (*s == '\'')
            out("&#39;");
        else
            putchar(*s);
    }
}

void link_(const char *a, const char *t)
{
    printf("<a class=btn href='/cgi-bin/retail.cgi?action=%s'>%s</a>", a, t);
}

void page(const char *title)
{
    (void)title;
    printf("Content-Type: text/html; charset=utf-8\r\n\r\n<!doctype html><html><head><meta "
           "charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'><link "
           "rel=stylesheet href='/retail/style.css?v=7'><title>Retail "
           "Store</"
           "title><script>try{document.documentElement.dataset.theme=localStorage.theme||\"dark\"}"
           "catch(e){}function flip(){var "
           "d=document.documentElement.dataset;d.theme=d.theme===\"light\"?\"dark\":\"light\";try{"
           "localStorage.theme=d.theme}catch(e){}}</script></head><body><header><a class=logo "
           "href=/cgi-bin/retail.cgi>Retail <em>Store</em></a><nav>");
    link_("", "Store");
    if (!strcmp(role, "CUSTOMER")) {
        link_("cart", "Cart");
        link_("orders", "Orders");
        link_("wallet", "Wallet");
    }
    link_("admin", "Admin panel");
    if (*user) {
        out("<span class=who>");
        h(user);
        out("</span>");
        link_("password", "Password");
        if (!strcmp(role, "CUSTOMER"))
            link_("delete", "Delete account");
        link_("logout", "Logout");
    } else {
        link_("login", "Login");
        link_("register", "Register");
    }
    out("<button type=button class=mode onclick=flip() aria-label='Switch day or night' "
        "title='Switch day or night'></button></nav></header><main>");
    char m[16];
    field("msg", m, sizeof m);
    const char *t =
        !strcmp(m, "badlogin")     ? "Wrong username or password."
        : !strcmp(m, "mismatch")   ? "Passwords do not match."
        : !strcmp(m, "taken")      ? "Username is taken or not allowed."
        : !strcmp(m, "registered") ? "Account created. Please log in."
        : !strcmp(m, "funds")      ? "Not enough wallet balance. Add money first."
        : !strcmp(m, "stock")      ? "Not enough stock. Remove the item and add a smaller quantity."
        : !strcmp(m, "added")      ? "Money added to your wallet."
        : !strcmp(m, "nodelete") ? "Not deleted. Passwords must match and be correct." :
                    !strcmp(m, "deleted")  ? "Your account was deleted." :
                    !strcmp(m, "cancelled") ? "Order cancelled. Money returned to your wallet." :
                    !strcmp(m, "nocancel")  ? "This order can no longer be cancelled." :
                    !strcmp(m, "badadmin")   ? "Wrong admin password."
        : !strcmp(m, "limit")   ? "You cannot add more than the available stock (check your cart)."
        : !strcmp(m, "changed") ? "Password updated."
        : !strcmp(m, "firstlogin") ? "First login: please set a new admin password before you continue."
        : !strcmp(m, "samepass")   ? "The new password must be different from the default password."
        : !strcmp(m, "badpass")
            ? "Not changed. Check current password; new one needs 6+ characters and must match."
            : NULL;
    if (t)
        printf("<p class=msg>%s</p>", t);
}

void endpage(void)
{
    out("</main></body></html>");
}

void table(const char *title, const char *head, const char *sql)
{
    if (!query(sql))
        return;
    MYSQL_RES *r = mysql_store_result(db);
    if (!r)
        return;
    MYSQL_ROW row;
    printf("<section class=card><h2>%s</h2><div class=scroll><table><tr>%s</tr>", title, head);
    unsigned n = mysql_num_fields(r);
    while ((row = mysql_fetch_row(r))) {
        out("<tr>");
        for (unsigned i = 0; i < n; i++) {
            out("<td>");
            h(row[i] ? row[i] : "");
            out("</td>");
        }
        out("</tr>");
    }
    out("</table></div></section>");
    mysql_free_result(r);
}
