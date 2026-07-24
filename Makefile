CC = gcc
CFLAGS_DEBUG = -g -w -I../Algorithm_Framework/AlgoFw/component/signal/ -I../Algorithm_Framework/AlgoFw/include -I../Algorithm_Framework -I./ -I../Algorithm_Framework/_develop_proj_sim
CFLAGS_RELEASE = -O2 -w -I../Algorithm_Framework/AlgoFw/component/signal/ -I../Algorithm_Framework/AlgoFw/include -I../Algorithm_Framework
LDFLAGS = ../Algorithm_Framework/build/libAlgorithm_Framework.a -L/usr/local/lib -lcjson
LDSCRIPT = algo_demo.lds
TARGET = Algo_Demo
SRCS = $(wildcard *.c) $(wildcard platform/*.c)
BUILD_DIR = build
OBJS_DEBUG = $(patsubst %.c,$(BUILD_DIR)/debug_%.o,$(notdir $(SRCS)))
OBJS_RELEASE = $(patsubst %.c,$(BUILD_DIR)/release_%.o,$(notdir $(SRCS)))
BLUE = \033[1;34m
GREEN = \033[1;32m
YELLOW = \033[1;33m
RED = \033[1;31m
NC = \033[0m

all: release

.PHONY: libAlgorithm_Framework
libAlgorithm_Framework:
	@printf "$(BLUE)[CMAKE] Configuring Algorithm_Framework...$(NC)\n"
# 	cmake ../Algorithm_Framework -B ../Algorithm_Framework/build
	@printf "$(BLUE)[CMAKE] Building Algorithm_Framework...$(NC)\n"
# 	cmake --build ../Algorithm_Framework/build --target Algorithm_Framework
	@printf "$(GREEN)[DONE] Algorithm_Framework ready.$(NC)\n"

debug: CFLAGS=$(CFLAGS_DEBUG)
debug: libAlgorithm_Framework clean $(BUILD_DIR) $(TARGET)_debug

release: CFLAGS=$(CFLAGS_RELEASE)
release: libAlgorithm_Framework $(BUILD_DIR) $(TARGET)

$(BUILD_DIR):
	@printf "$(YELLOW)[MKDIR] Creating build directory: $(BUILD_DIR)$(NC)\n"
	mkdir -p $(BUILD_DIR)

$(TARGET)_debug: $(OBJS_DEBUG)
	@printf "$(BLUE)[LINK] Linking debug target: $@$(NC)\n"
	$(CC) -o $@ $^ $(LDFLAGS) -lm -Wl,-T,algo_demo.lds -Wl,-Map,$(BUILD_DIR)/$@.map
	@printf "$(GREEN)[DONE] Built debug target: $@$(NC)\n"

$(TARGET): $(OBJS_RELEASE)
	@printf "$(BLUE)[LINK] Linking release target: $@$(NC)\n"
	$(CC) -o $@ $^ $(LDFLAGS) -lm -Wl,-T,$(LDSCRIPT) -Wl,-Map,$(BUILD_DIR)/$@.map
	@printf "$(GREEN)[DONE] Built release target: $@$(NC)\n"

$(BUILD_DIR)/debug_%.o: %.c
	@printf "$(YELLOW)[CC][DEBUG] $< -> $@$(NC)\n"
	$(CC) $(CFLAGS_DEBUG) -c $< -o $@

$(BUILD_DIR)/debug_%.o: platform/%.c
	@printf "$(YELLOW)[CC][DEBUG] $< -> $@$(NC)\n"
	$(CC) $(CFLAGS_DEBUG) -c $< -o $@

$(BUILD_DIR)/release_%.o: %.c
	@printf "$(YELLOW)[CC][RELEASE] $< -> $@$(NC)\n"
	$(CC) $(CFLAGS_RELEASE) -c $< -o $@

$(BUILD_DIR)/release_%.o: platform/%.c
	@printf "$(YELLOW)[CC][RELEASE] $< -> $@$(NC)\n"
	$(CC) $(CFLAGS_RELEASE) -c $< -o $@

clean:
	@printf "$(RED)[CLEAN] Removing build artifacts...$(NC)\n"
	rm -rf $(BUILD_DIR) $(TARGET) $(TARGET)_debug