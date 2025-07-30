CC = gcc
CFLAGS_DEBUG = -g -Wall -I../Algorithm_Framework/AlgoFw/component/signal/ -I../Algorithm_Framework/AlgoFw/include
CFLAGS_RELEASE = -O2 -Wall -I../Algorithm_Framework/AlgoFw/component/signal/ -I../Algorithm_Framework/AlgoFw/include
LDFLAGS = ../Algorithm_Framework/build/libAlgorithm_Framework.a -L/usr/local/lib -lcjson
LDSCRIPT = algo_demo.lds
TARGET = Algo_Demo
SRCS = $(wildcard *.c) $(wildcard platform/*.c)
BUILD_DIR = build
OBJS_DEBUG = $(patsubst %.c,$(BUILD_DIR)/debug_%.o,$(notdir $(SRCS)))
OBJS_RELEASE = $(patsubst %.c,$(BUILD_DIR)/release_%.o,$(notdir $(SRCS)))

all: release

debug: CFLAGS=$(CFLAGS_DEBUG)
debug: clean $(BUILD_DIR) $(TARGET)_debug

release: CFLAGS=$(CFLAGS_RELEASE)
release: $(BUILD_DIR) $(TARGET)

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(TARGET)_debug: $(OBJS_DEBUG)
	$(CC) -o $@ $^ $(LDFLAGS) -lm -Wl,-T,algo_demo.lds -Wl,-Map,$(BUILD_DIR)/$@.map

$(TARGET): $(OBJS_RELEASE)
	$(CC) -o $@ $^ $(LDFLAGS) -lm -Wl,-T,$(LDSCRIPT) -Wl,-Map,$(BUILD_DIR)/$@.map

$(BUILD_DIR)/debug_%.o: %.c
	$(CC) $(CFLAGS_DEBUG) -c $< -o $@

$(BUILD_DIR)/debug_%.o: platform/%.c
	$(CC) $(CFLAGS_DEBUG) -c $< -o $@

$(BUILD_DIR)/release_%.o: %.c
	$(CC) $(CFLAGS_RELEASE) -c $< -o $@

$(BUILD_DIR)/release_%.o: platform/%.c
	$(CC) $(CFLAGS_RELEASE) -c $< -o $@

clean:
	rm -rf $(BUILD_DIR) $(TARGET) $(TARGET)_debug