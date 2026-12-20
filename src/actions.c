#include "common.h"
#include "ipc.h"
#include "http.h"
#include "database.h"
#include "auth.h"
#include "shop.h"
#include "checkout.h"
#include "actions.h"

void action(void)
{
    char act[32], name[80], val[32], q[512], en[160];
    field("action", act, sizeof act);
    if (!strcmp(act, "register") || !strcmp(act, "login")) {
        login_register(act);
        return;
    }
    field("name", name, sizeof name);
    field("price", val, sizeof val);
    int price = atoi(val);
    field("stock", val, sizeof val);
    int stock = atoi(val);
    field("id", val, sizeof val);
    int id = atoi(val);
    field("qty", val, sizeof val);
    int qty = atoi(val);
    if (!strcmp(act, "register") || !strcmp(act, "login")) {
        login_register(act);
        return;
    }
    if (!strcmp(act, "logout")) {
        snprintf(q, sizeof q, "DELETE FROM sessions WHERE token='%s'", token);
        query(q);
        printf("Set-Cookie: retail_sid=; Path=/; Max-Age=0; HttpOnly; SameSite=Lax\r\n");
        redirect("/cgi-bin/retail.cgi");
        return;
    }
    if (must_change && strcmp(act, "passwd")) {   /* default admin password: only the change form is allowed */
        redirect("/cgi-bin/retail.cgi?action=password&msg=firstlogin");
        return;
    }
    if (!strcmp(act, "admin_login")) {
        char pw[80];
        field("password", pw, sizeof pw);
        query("INSERT IGNORE INTO users(username,password_hash,role,balance) "
              "VALUES('admin','!','ADMIN',0)");
        if (!checkpw("admin", pw)) {
            sleep(1);
            redirect("/cgi-bin/retail.cgi?action=admin&msg=badadmin");
            return;
        }
        unsigned char rb[32];
        FILE *f = fopen("/dev/urandom", "rb");
        if (!f || fread(rb, 1, 32, f) != 32) {
            if (f)
                fclose(f);
            redirect("/cgi-bin/retail.cgi?action=admin");
            return;
        }
        fclose(f);
        for (int i = 0; i < 32; i++)
            sprintf(token + i * 2, "%02x", rb[i]);
        snprintf(q, sizeof q,
                 "INSERT INTO sessions(token,user_id,expires_at) SELECT "
                 "'%s',id,DATE_ADD(NOW(),INTERVAL 1 DAY) FROM users WHERE username='admin'",
                 token);
        if (query(q))
            printf("Set-Cookie: retail_sid=%s; Path=/; HttpOnly; SameSite=Lax\r\n", token);
        redirect(admin_is_default() ? "/cgi-bin/retail.cgi?action=password&msg=firstlogin"
                                    : "/cgi-bin/retail.cgi?action=admin");
        return;
    }
    if (!strcmp(act, "delete_account") && !strcmp(role, "CUSTOMER")) {
        char p1[80], p2[80], eu[96];
        field("password", p1, sizeof p1);
        field("password2", p2, sizeof p2);
        sqlq(user, eu, sizeof eu);
        if (strcmp(p1, p2) || !checkpw(eu, p1)) {
            redirect("/cgi-bin/retail.cgi?action=delete&msg=nodelete");
            return;
        }
        /* Remove login and cart. Orders stay, without the name, so sales reports stay correct. */
        snprintf(q, sizeof q,
                 "DELETE c FROM cart_items c JOIN users u ON u.id=c.user_id WHERE u.username='%s'",
                 eu);
        query(q);
        snprintf(q, sizeof q,
                 "DELETE s FROM sessions s JOIN users u ON u.id=s.user_id WHERE u.username='%s'",
                 eu);
        query(q);
        snprintf(q, sizeof q,
                 "UPDATE users SET username=CONCAT('deleted#',id), password_hash='!', balance=0 "
                 "WHERE username='%s' AND role='CUSTOMER'",
                 eu);
        query(q);
        redirect("/cgi-bin/retail.cgi?action=register&msg=deleted");
        return;
    }
    if (!strcmp(act, "passwd") && *user) {
        char old[80], p1[80], p2[80], hs[128], eu[96];
        field("old", old, sizeof old);
        field("password", p1, sizeof p1);
        field("password2", p2, sizeof p2);
        sqlq(user, eu, sizeof eu);
        if (must_change && !strcmp(p1, default_admin_password())) {
            redirect("/cgi-bin/retail.cgi?action=password&msg=samepass");
            return;
        }
        if (strlen(p1) < 6 || strcmp(p1, p2) || !checkpw(eu, old) || !newhash(p1, hs, sizeof hs)) {
            redirect("/cgi-bin/retail.cgi?action=password&msg=badpass");
            return;
        }
        snprintf(q, sizeof q, "UPDATE users SET password_hash='%s' WHERE username='%s'", hs, eu);
        query(q);
        snprintf(q, sizeof q,
                 "DELETE s FROM sessions s JOIN users u ON u.id=s.user_id WHERE u.username='%s' "
                 "AND s.token<>'%s'",
                 eu, token);
        query(q);
        redirect(!strcmp(role, "ADMIN") ? "/cgi-bin/retail.cgi?action=admin&msg=changed"
                                        : "/cgi-bin/retail.cgi?action=password&msg=changed");
        return;
    }
    if ((!strcmp(act, "topup") || !strcmp(act, "cart_remove")) && !strcmp(role, "CUSTOMER")) {
        char eu[96];
        sqlq(user, eu, sizeof eu);
        if (!strcmp(act, "topup")) {
            field("amount", val, sizeof val);
            int m = atoi(val);
            if (m > 0 && m <= 50000) {
                snprintf(q, sizeof q, "UPDATE users SET balance=balance+%d WHERE username='%s'", m,
                         eu);
                query(q);
            }
            redirect("/cgi-bin/retail.cgi?action=wallet&msg=added");
        } else {
            snprintf(q, sizeof q,
                     "DELETE c FROM cart_items c JOIN users u ON u.id=c.user_id WHERE "
                     "u.username='%s' AND c.product_id=%d",
                     eu, id);
            query(q);
            redirect("/cgi-bin/retail.cgi?action=cart");
        }
        return;
    }
    if (!strcmp(act, "cart_add") && !strcmp(role, "CUSTOMER") && id > 0 && qty > 0) {
        char eu[96];
        sqlq(user, eu, sizeof eu);
        snprintf(q, sizeof q,
                 "INSERT INTO cart_items(user_id,product_id,quantity) SELECT u.id,p.id,%d FROM "
                 "users u JOIN products p ON p.id=%d AND p.active=1 WHERE u.username='%s' AND "
                 "%d+COALESCE((SELECT c.quantity FROM cart_items c WHERE c.user_id=u.id AND "
                 "c.product_id=p.id),0)<=p.stock ON DUPLICATE KEY UPDATE "
                 "quantity=cart_items.quantity+VALUES(quantity)",
                 qty, id, eu, qty);
        if (!query(q) || mysql_affected_rows(db) == 0) {
            redirect("/cgi-bin/retail.cgi?msg=limit");
            return;
        }
        redirect("/cgi-bin/retail.cgi?action=cart");
        return;
    }
    if (!strcmp(act, "checkout") && !strcmp(role, "CUSTOMER")) {
        checkout();
        return;
    }
    if ((!strcmp(act, "product_add") || !strcmp(act, "product_edit")) && !strcmp(role, "ADMIN") &&
        price > 0 && stock >= 0) {
        sqlq(name, en, sizeof en);
        sem_t *s = sem_open("/retail_inventory", O_CREAT, 0600, 1);
        if (s != SEM_FAILED) {
            sem_wait(s);
            if (!strcmp(act, "product_add"))
                snprintf(q, sizeof q, "INSERT INTO products(name,price,stock) VALUES('%s',%d,%d)",
                         en, price, stock);
            else
                snprintf(q, sizeof q, "UPDATE products SET name='%s',price=%d,stock=%d WHERE id=%d",
                         en, price, stock, id);
            query(q);
            sem_post(s);
            sem_close(s);
        }
        redirect("/cgi-bin/retail.cgi?action=admin");
        return;
    }
    if (!strcmp(act, "product_delete") && !strcmp(role, "ADMIN")) {
        snprintf(q, sizeof q, "UPDATE products SET active=0 WHERE id=%d", id);
        query(q);
        redirect("/cgi-bin/retail.cgi?action=admin");
        return;
    }
    if (!strcmp(act, "cancel_order") && !strcmp(role, "CUSTOMER")) {
        char eu[96];
        sqlq(user, eu, sizeof eu);
        if (!query("START TRANSACTION"))
            return;
        /* Only the owner can cancel, and only while the order is still PLACED. */
        snprintf(q, sizeof q,
                 "UPDATE orders o JOIN users u ON u.id=o.user_id SET o.status='CANCELLED' "
                 "WHERE o.id=%d AND u.username='%s' AND o.status='PLACED'",
                 id, eu);
        int ok = query(q) && mysql_affected_rows(db) == 1;
        if (ok) {
            snprintf(q, sizeof q,
                     "UPDATE products p JOIN order_items i ON i.product_id=p.id "
                     "SET p.stock=p.stock+i.quantity WHERE i.order_id=%d",
                     id);
            ok = query(q);
        }
        if (ok) {
            snprintf(q, sizeof q,
                     "UPDATE users u JOIN orders o ON o.user_id=u.id "
                     "SET u.balance=u.balance+o.total WHERE o.id=%d",
                     id);
            ok = query(q);
        }
        if (ok && query("COMMIT")) {
            audit("order-cancelled");
            redirect("/cgi-bin/retail.cgi?action=orders&msg=cancelled");
        } else {
            query("ROLLBACK");
            redirect("/cgi-bin/retail.cgi?action=orders&msg=nocancel");
        }
        return;
    }
    if (!strcmp(act, "status") && !strcmp(role, "ADMIN")) {
        snprintf(q, sizeof q,
                 "UPDATE orders SET status=CASE status WHEN 'PLACED' THEN 'SHIPPED' WHEN 'SHIPPED' "
                 "THEN 'DELIVERED' ELSE status END WHERE id=%d",
                 id);
        query(q);
        redirect("/cgi-bin/retail.cgi?action=admin");
        return;
    }
}
