# Makefile for Memory Simulator
# Operating Systems Assignment

CC = gcc
CFLAGS = -Wall -Wextra -std=c11 -O2
DEBUG_FLAGS = -g -DDEBUG
TARGET = memory_simulator
SRC = memory_simulator.c

# Default target
all: $(TARGET)

# Build the simulator
$(TARGET): $(SRC)
	@echo "Compiling memory simulator..."
	$(CC) $(CFLAGS) -o $(TARGET) $(SRC)
	@echo "Build successful! Run with: ./$(TARGET)"

# Build with debug symbols
debug: CFLAGS += $(DEBUG_FLAGS)
debug: clean $(TARGET)
	@echo "Debug build complete. Use with gdb: gdb ./$(TARGET)"

# Run the simulator
run: $(TARGET)
	@echo "Running memory simulator..."
	@./$(TARGET)

# Clean build artifacts
clean:
	@echo "Cleaning build artifacts..."
	rm -f $(TARGET) *.o *.out gmon.out
	@echo "Clean complete."

# Run with valgrind for memory leak detection
valgrind: $(TARGET)
	@echo "Running valgrind memory check..."
	valgrind --leak-check=full --show-leak-kinds=all ./$(TARGET)

# Build and run tests
test: $(TARGET)
	@echo "Building and running tests..."
	@./$(TARGET) > test_output.txt
	@echo "Test output saved to test_output.txt"
	@cat test_output.txt

# Display help
help:
	@echo "Memory Simulator Makefile"
	@echo "========================="
	@echo "Available targets:"
	@echo "  make           - Build the simulator"
	@echo "  make debug     - Build with debug symbols"
	@echo "  make run       - Build and run the simulator"
	@echo "  make test      - Run tests and save output"
	@echo "  make clean     - Remove build artifacts"
	@echo "  make valgrind  - Run with memory leak detection"
	@echo "  make help      - Show this help message"

.PHONY: all debug run clean valgrind test help