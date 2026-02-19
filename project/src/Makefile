obj-m := kvs_store.o

KDIR ?= /lib/modules/$(shell uname -r)/build
PWD  := $(shell pwd)

all:
	$(MAKE) -C $(KDIR) M=$(PWD) modules
	$(CC) -Wall -o ../kvs/put ../kvs/put.c
	$(CC) -Wall -o ../kvs/get ../kvs/get.c
	$(CC) -Wall -o ../kvs/remove ../kvs/remove.c

clean:
	$(MAKE) -C $(KDIR) M=$(PWD) clean
	$(RM) ../kvs/put ../kvs/get ../kvs/remove
