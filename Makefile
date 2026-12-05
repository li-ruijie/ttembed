CFLAGS ?= -O2
PREFIX ?= /usr/local

ttembed: ttembed.c
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $<

check: ttembed
	bash tests/run.sh ./ttembed

clean:
	rm -f ttembed

.PHONY: check clean
