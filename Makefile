CC     = gcc
CFLAGS = -Wall -Wextra -pthread

acrylic_painting: src/acrylic_painting.c
	$(CC) $(CFLAGS) src/acrylic_painting.c -o acrylic_painting

run: acrylic_painting
	./acrylic_painting

clean:
	rm -f acrylic_painting
