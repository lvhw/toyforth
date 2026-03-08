CC = gcc
CFLAGS = -Wall -W -O2

all: toyforth

toyforth: toyforth.c
	$(CC) $(CFLAGS) toyforth.c -o toyforth

clean:
	rm -rf toyforth





