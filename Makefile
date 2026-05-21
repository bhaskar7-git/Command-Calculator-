# ─── CLI Calculator Makefile ───────────────────────────────
CC      = gcc
TARGET  = calculator
SRC     = calculator.c
CFLAGS  = -Wall -Wextra -std=c11 -O2
LIBS    = -lm

.PHONY: all clean run

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -o $(TARGET) $(SRC) $(LIBS)
	@echo "Build successful → ./$(TARGET)"

clean:
	rm -f $(TARGET) calc_history.log

run: all
	./$(TARGET)
