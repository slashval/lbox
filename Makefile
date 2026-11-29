CC		= gcc
CFLAGS	= -std=c89 -Wall -Wextra -pedantic -Wno-long-long -O2 -Isrc $(shell sdl-config --cflags)
LDFLAGS = $(shell sdl-config --libs) -lm

TARGET  = pshot
SRCS    = src/main.c src/platform.c src/math3d.c src/draw.c src/raster.c
OBJS	= $(SRCS:.c=.o)

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(OBJS) -o $(TARGET) $(LDFLAGS)

src/%.o: src/%.c
	$(CC) $(CFLAGS) -c $< -o $@

run: $(TARGET)
	./$(TARGET)

clean:
	rm -f $(OBJS) $(TARGET)

.PHONY: all run clean

