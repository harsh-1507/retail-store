#include "common.h"
#include "http.h"
#include "database.h"
#include "ui.h"
#include "shop.h"
#include "auth.h"
#include "admin.h"

void admin(void)
{
    if (strcmp(role, "ADMIN")) {
        out("<section class='card auth'><h1>Admin panel</h1><form method=post><input type=hidden "
            "name=action value=admin_login><label>Admin password<input name=password type=password "
            "required></label><button>Enter</button></form>");
        if (admin_is_default()) {
            out("<p class=msg>First time here? The admin password is <b>");
            h(default_admin_password());
            out("</b>. You will be asked to change it right after you log in.</p>");
        }
        out("</section>");
        return;
    }
    out("<h1>Admin panel</h1>");
    char view[16];
    field("view", view, sizeof view);
    if (!strcmp(view, "reports")) {
        out("<p><a class=btn href='?action=admin'>Back to admin panel</a></p>");
        table("Summary", "<th>Users</th><th>Orders</th><th>Sales (₹)</th>",
              "SELECT (SELECT COUNT(*) FROM users WHERE "
              "role='CUSTOMER' AND username NOT LIKE 'deleted#%'),COUNT(*),COALESCE(SUM(total),0) FROM orders WHERE status<>'CANCELLED'");
        table("Best-selling items", "<th>Item</th><th>Units sold</th><th>Revenue (₹)</th>",
              "SELECT p.name,SUM(i.quantity),SUM(i.quantity*i.unit_price) FROM order_items i JOIN "
              "products p ON p.id=i.product_id "
              "JOIN orders o ON o.id=i.order_id WHERE o.status<>'CANCELLED' GROUP BY p.id,p.name ORDER BY 2 DESC LIMIT 10");
        table("Revenue by day", "<th>Date</th><th>Orders</th><th>Revenue (₹)</th>",
              "SELECT DATE(created_at),COUNT(*),SUM(total) FROM orders "
              "WHERE status<>'CANCELLED' GROUP BY DATE(created_at) "
              "ORDER BY 1 DESC LIMIT 14");
        table("Low stock (5 or less)", "<th>Item</th><th>Left</th>",
              "SELECT name,stock FROM products WHERE active=1 AND stock<=5 ORDER BY stock");
        table("Inventory levels", "<th>Item</th><th>Stock</th><th>Stock value (₹)</th>",
              "SELECT name,stock,price*stock FROM products WHERE active=1 ORDER BY name");
        table("Sales by customer", "<th>Customer</th><th>Orders</th><th>Spent (₹)</th>",
              "SELECT u.username,COUNT(*),SUM(o.total) FROM orders o JOIN users u ON "
              "u.id=o.user_id "
              "WHERE o.status<>'CANCELLED' GROUP BY u.id,u.username ORDER BY 3 DESC");
        return;
    }
    out("<p><a class=btn href='?action=admin&view=reports'>Reports</a></p>");
    out("<section class=card><h2>Add item</h2><form class=row method=post><input type=hidden "
        "name=action value=product_add><input name=name placeholder=Name required><input "
        "name=price type=number min=1 placeholder=Price required><input name=stock type=number "
        "min=0 placeholder=Stock required><button>Add</button></form></section><section "
        "class=card><h2>Items</h2>");
    if (query("SELECT id,name,price,stock FROM products WHERE active=1 ORDER BY id")) {
        MYSQL_RES *r = mysql_store_result(db);
        MYSQL_ROW row;
        while (r && (row = mysql_fetch_row(r))) {
            printf("<form class=row method=post><input type=hidden name=id value=%s><input "
                   "name=name value='",
                   row[0]);
            h(row[1]);
            printf("' required><input name=price type=number min=1 value=%s><input name=stock "
                   "type=number min=0 value=%s><button name=action "
                   "value=product_edit>Save</button><button class=danger name=action "
                   "value=product_delete>Delete</button></form>",
                   row[2], row[3]);
        }
        if (r)
            mysql_free_result(r);
    }
    out("</section>");
    table("Users", "<th>ID</th><th>Username</th><th>Role</th><th>Wallet (₹)</th><th>Joined</th>",
          "SELECT id,username,role,balance,created_at FROM users "
          "WHERE username NOT LIKE 'deleted#%' ORDER BY id");
    orders();
}
