WINDOWSFLAGS := -lwinmm -lgdi32
LINUXFLAGS := -lX11

OSFLAGS := $(WINDOWSFLAGS) # Change depending on OS (manually)

CC := gcc
CFLAGS := -Wall -Wextra -I./ext -O0 -g -DDEBUG
CRFLAGS := -Wall -Wextra -I./ext -O3
LDFLAGS := -L./ext -lraylib -lopengl32 $(OSFLAGS)

TARGET := chip8
SRC := chip8.c
OBJ := $(patsubst %.c, %.o, $(SRC))

$(TARGET): $(OBJ)
	$(CC) -o $@ $^ $(LDFLAGS)

$(OBJ): %.o: %.c
	$(CC) -c $< -o $@ $(CFLAGS)

.PHONY: clean release

clean:
	rm -f $(TARGET) $(OBJ)
