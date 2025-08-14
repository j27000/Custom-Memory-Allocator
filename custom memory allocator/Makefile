# Compiler
CC = gcc

# Compiler flags
CFLAGS = -Wall -Werror -g

# Source files
SRC = memory_manager.c bitmap.c

# Object files
OBJ = memory_manager.o bitmap.o

# Static library
LIB = memory_manager.a

# Default target
all: $(LIB)

# Compile source files into object files
%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

# Create static library from object files
$(LIB): $(OBJ)
	ar rcs $@ $^

# Clean up generated files
clean:
	rm -f $(OBJ) $(LIB)

# Phony targets
.PHONY: all clean