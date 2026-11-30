CC      = gcc
# Warnings required by the task (-Werror: every warning stops the build).
# -Iinclude: also look for headers in include/
# -MMD -MP: write .d files so a header change rebuilds the .c files that use it
# -pthread: we use a mutex shared with the network thread
CFLAGS  = -Wall -Wextra -Werror -Iinclude -MMD -MP -pthread
# Libraries to link: pthreads, libmosquitto.so and libcjson.so
LDLIBS  = -pthread -lmosquitto -lcjson

TARGET  = iot_monitor
SRC     = $(wildcard src/*.c)
OBJ     = $(SRC:src/%.c=build/%.o)
DEP     = $(OBJ:.o=.d)

# First rule = default: plain "make" builds everything
all: $(TARGET)

# Link: combine all object files and the libraries into the program
$(TARGET): $(OBJ)
	$(CC) -o $@ $^ $(LDLIBS)

# Compile: each src/X.c becomes build/X.o (only if X.c or its headers changed)
build/%.o: src/%.c | build
	$(CC) $(CFLAGS) -c $< -o $@

# Create the build folder if it does not exist yet
build:
	mkdir -p build

# Unit tests: only the tested module + the test file (src/main.c has its own main)
TEST_BIN = build/test_telemetry
test: $(TEST_BIN)
	./$(TEST_BIN)

$(TEST_BIN): tests/test_telemetry.c src/telemetry.c | build
	$(CC) $(CFLAGS) -o $@ $^ -lcmocka -lcjson

# Remove all build output
clean:
	rm -rf build $(TARGET)

# Load the header dependency files written by -MMD (silently skip if missing)
-include $(DEP) $(TEST_BIN).d

# all, test and clean are actions, not files
.PHONY: all test clean
