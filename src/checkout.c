#include "common.h"
#include "http.h"
#include "database.h"
#include "shop.h"
#include "checkout.h"
#include "ipc.h"

void checkout(void)
{
    char q[512];
    sem_t *s = sem_open("/retail_checkout", O_CREAT, 0600, 1);
    if (s != SEM_FAILED) {
        sem_wait(s);
        char uname[96];
        sqlq(user, uname, sizeof uname);
        if (!query("START TRANSACTION")) {
            sem_post(s);
            sem_close(s);
            redirect("/cgi-bin/retail.cgi?action=cart");
            return;
        }
        snprintf(q, sizeof q,
                 "SELECT c.product_id,c.quantity,p.price,IF(p.active,p.stock,0) FROM "
                 "cart_items c JOIN users u ON u.id=c.user_id JOIN products p ON "
                 "p.id=c.product_id WHERE u.username='%s' ORDER BY p.id FOR UPDATE",
                 uname);
        if (query(q)) {
            MYSQL_RES *r = mysql_store_result(db);
            MYSQL_ROW row;
            long total = 0;
            int valid = 1;
            typedef struct {
                int pid, qty, price;
            } Item;
            Item items[256];
            int n = 0;
            while (r && (row = mysql_fetch_row(r)) && n < 256) {
                items[n] = (Item){atoi(row[0]), atoi(row[1]), atoi(row[2])};
                if (atoi(row[3]) < items[n].qty)
                    valid = 0;
                total += (long)items[n].price * items[n].qty;
                n++;
            }
            if (r)
                mysql_free_result(r);
            snprintf(q, sizeof q, "SELECT id,balance FROM users WHERE username='%s' FOR UPDATE",
                     uname);
            MYSQL_RES *ur = NULL;
            MYSQL_ROW urow = NULL;
            if (query(q)) {
                ur = mysql_store_result(db);
                urow = ur ? mysql_fetch_row(ur) : NULL;
            }
            if (!urow || !valid || !n || atol(urow[1]) < total) {
                if (ur)
                    mysql_free_result(ur);
                query("ROLLBACK");
                sem_post(s);
                sem_close(s);
                redirect(!valid ? "/cgi-bin/retail.cgi?action=cart&msg=stock"
                                : "/cgi-bin/retail.cgi?action=cart&msg=funds");
                return;
            }
            char uid[24];
            snprintf(uid, sizeof uid, "%s", urow[0]);
            if (ur)
                mysql_free_result(ur);
            snprintf(q, sizeof q,
                     "INSERT INTO orders(user_id,total,status) VALUES(%s,%ld,'PLACED')", uid,
                     total);
            if (query(q)) {
                long oid = mysql_insert_id(db);
                int ok = 1;
                for (int i = 0; i < n; i++) {
                    snprintf(q, sizeof q, "UPDATE products SET stock=stock-%d WHERE id=%d",
                             items[i].qty, items[i].pid);
                    if (!query(q))
                        ok = 0;
                    snprintf(q, sizeof q,
                             "INSERT INTO order_items(order_id,product_id,quantity,unit_price) "
                             "VALUES(%ld,%d,%d,%d)",
                             oid, items[i].pid, items[i].qty, items[i].price);
                    if (!query(q))
                        ok = 0;
                }
                snprintf(q, sizeof q, "UPDATE users SET balance=balance-%ld WHERE id=%s", total,
                         uid);
                if (!query(q))
                    ok = 0;
                snprintf(q, sizeof q,
                         "DELETE c FROM cart_items c JOIN users u ON u.id=c.user_id WHERE "
                         "u.username='%s'",
                         uname);
                if (!query(q))
                    ok = 0;
                if (ok && query("COMMIT"))
                    audit("checkout-committed");
                else
                    query("ROLLBACK");
            } else
                query("ROLLBACK");
        }
        sem_post(s);
        sem_close(s);
    }
    redirect("/cgi-bin/retail.cgi?action=orders");
    return;
}
