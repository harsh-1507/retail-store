CC      = gcc
CFLAGS  = -std=c11 -Wall -Wextra -O2 -pthread -Iinclude -I/usr/include/mysql
WEB     = main http database auth ui shop checkout admin actions ipc
OBJ     = $(WEB:%=build/%.o)

all: retail.cgi server ipc_demo

build/%.o: src/%.c $(wildcard include/*.h)
	@mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

retail.cgi: $(OBJ)
	$(CC) $(CFLAGS) $^ -o $@ -lmysqlclient -lcrypt

server: build/server.o
	$(CC) $(CFLAGS) $^ -o $@

ipc_demo: build/ipc_demo.o
	$(CC) $(CFLAGS) $^ -o $@

database:
	sudo mysql < sql/schema.sql

deploy: all
	sudo mkdir -p /var/www/retail
	sudo install -m 0755 retail.cgi /usr/lib/cgi-bin/retail.cgi
	sudo install -m 0644 web/style.css /var/www/retail/style.css
	sudo install -m 0755 server /usr/local/bin/retail-server
	sudo cp apache/retailos.conf /etc/apache2/conf-available/retailos.conf
	sudo a2enmod cgi env
	sudo a2enconf retailos
	sudo systemctl restart mysql apache2

run-server:
	sudo -u www-data /usr/local/bin/retail-server

clean:
	rm -rf build retail.cgi server ipc_demo

.PHONY: all database deploy run-server clean
