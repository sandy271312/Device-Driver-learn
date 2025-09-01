obj-m += mychardev.o

KDIR := /lib/modules/$(shell uname -r)/build
PWD  := $(shell pwd)

# Paths to your signing keys
PRIV_KEY := $(PWD)/MOK.priv
DER_CERT := $(PWD)/MOK.der

all:
	$(MAKE) -C $(KDIR) M=$(PWD) modules
	@if [ -f $(PRIV_KEY) ] && [ -f $(DER_CERT) ]; then \
		echo "Signing module..."; \
		/usr/src/linux-headers-$(shell uname -r)/scripts/sign-file sha256 \
			$(PRIV_KEY) $(DER_CERT) $(PWD)/mychardev.ko; \
	else \
		echo "WARNING: Signing keys not found. Build done without signing."; \
	fi

clean:
	$(MAKE) -C $(KDIR) M=$(PWD) clean

