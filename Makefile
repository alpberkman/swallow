CFLAGS ?= -O2 -Wall -Wextra

swallow: swallow.c
	$(CC) $(CFLAGS) -o $@ $< -lX11

clean:
	rm -f swallow

.PHONY: clean
