KDIR ?= /lib/modules/$(shell uname -r)/build

obj-m += tsulab_workqueue.o

.PHONY: all clean

all:
	$(MAKE) -C "$(KDIR)" M="$(CURDIR)" modules

clean:
	$(MAKE) -C "$(KDIR)" M="$(CURDIR)" clean
