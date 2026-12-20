#include "common.h"
#include "database.h"
#include "ui.h"
#include "shop.h"

void products(void)
{
    if (!query("SELECT id,name,price,stock FROM products WHERE active=1 ORDER BY id"))
        return;
    MYSQL_RES *r = mysql_store_result(db);
    MYSQL_ROW row;
    out("<section class=hero><h1>Everyday essentials</h1><p>Simple shopping with live "
        "inventory.</p></section><h2>Products</h2><div class=grid>");
    while (r && (row = mysql_fetch_row(r))) {
        printf("<article class=card><small>PRODUCT #%s</small><h3>", row[0]);
        h(row[1]);
        printf("</h3><p class=price>₹%s</p><p>In stock: %s</p>", row[2], row[3]);
        if (!strcmp(role, "CUSTOMER") && atoi(row[3]) < 1)
            out("<p class=msg>Out of stock</p>");
        else if (!strcmp(role, "CUSTOMER"))
            printf("<form method=post><input type=hidden name=action value=cart_add><input "
                   "type=hidden name=id value=%s><label>Qty<input name=qty type=number min=1 "
                   "max=%s value=1 required></label><button>Add to cart</button></form>",
                   row[0], row[3]);
        else if (!*user)
            out("<a class=btn href='?action=login'>Login to order</a>");
        out("</article>");
    }
    if (r)
        mysql_free_result(r);
    out("</div>");
}

void show_cart(void)
{
    char q[256], eu[96];
    sqlq(user, eu, sizeof eu);
    snprintf(q, sizeof q,
             "SELECT c.product_id,p.name,c.quantity,p.price FROM cart_items c JOIN users u ON "
             "u.id=c.user_id JOIN products p ON p.id=c.product_id WHERE u.username='%s'",
             eu);
    if (!query(q))
        return;
    MYSQL_RES *r = mysql_store_result(db);
    MYSQL_ROW row;
    long total = 0;
    out("<h1>Your cart</h1><div class=grid>");
    while (r && (row = mysql_fetch_row(r))) {
        out("<article class=card><h3>");
        h(row[1]);
        printf("</h3><p>%s × ₹%s</p><form method=post><input type=hidden name=action "
               "value=cart_remove><input type=hidden name=id value=%s><button "
               "class=danger>Remove</button></form></article>",
               row[2], row[3], row[0]);
        total += atol(row[2]) * atol(row[3]);
    }
    if (r)
        mysql_free_result(r);
    if (!total)
        out("</div><p>Your cart is empty.</p>");
    else
        printf("</div><section class=card><h2>Total ₹%ld</h2><form method=post><input type=hidden "
               "name=action value=checkout><button>Pay with wallet</button></form></section>",
               total);
}

void wallet(void)
{
    char q[256], eu[96];
    sqlq(user, eu, sizeof eu);
    snprintf(q, sizeof q, "SELECT balance FROM users WHERE username='%s'", eu);
    table("Digital wallet", "<th>Balance (₹)</th>", q);
    out("<section class='card auth'><h2>Add money</h2><form method=post><input type=hidden "
        "name=action value=topup><label>Amount (₹)<input name=amount type=number min=1 max=50000 "
        "required></label><button>Add to wallet</button></form></section>");
}

void orders(void)
{
    char q[1024], eu[96], w[160] = "";
    if (strcmp(role, "ADMIN")) {
        sqlq(user, eu, sizeof eu);
        snprintf(w, sizeof w, "WHERE u.username='%s'", eu);
    }
    snprintf(q, sizeof q,
             "SELECT o.id,o.total,o.status,o.created_at,u.username,GROUP_CONCAT(CONCAT(p.name,' × "
             "',i.quantity,' @ ₹',i.unit_price,' = ₹',i.quantity*i.unit_price) SEPARATOR '\n') "
             "FROM orders o JOIN users u ON u.id=o.user_id JOIN order_items i ON i.order_id=o.id "
             "JOIN products p ON p.id=i.product_id %s GROUP BY "
             "o.id,o.total,o.status,o.created_at,u.username ORDER BY o.id DESC",
             w);
    if (!query(q))
        return;
    MYSQL_RES *r = mysql_store_result(db);
    MYSQL_ROW row;
    out("<h1>Order history</h1><div class=grid>");
    while (r && (row = mysql_fetch_row(r))) {
        printf("<article class=card><small>ORDER #%s · %s</small><h3>Status: %s</h3>", row[0],
               row[3], row[2]);
        if (!strcmp(role, "ADMIN")) {
            out("<p>Customer: ");
            h(row[4]);
            out("</p>");
        }
        out("<p class=items>");
        h(row[5] ? row[5] : "");
        printf("</p><p class=price>Total: ₹%s</p>", row[1]);
        if (!strcmp(role, "ADMIN") && strcmp(row[2], "DELIVERED") && strcmp(row[2], "CANCELLED"))
            printf("<form method=post><input type=hidden name=action value=status><input "
                   "type=hidden name=id value=%s><button>Advance status</button></form>",
                   row[0]);
        if (!strcmp(role, "CUSTOMER") && !strcmp(row[2], "PLACED"))
            printf("<form method=post onsubmit=\"return confirm('Cancel this order?')\"><input type=hidden name=action value=cancel_order><input "
                   "type=hidden name=id value=%s><button class=danger>Cancel order</button></form>",
                   row[0]);
        out("</article>");
    }
    if (r)
        mysql_free_result(r);
    out("</div>");
}
