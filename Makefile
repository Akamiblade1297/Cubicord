.DEFAULT_GOAL := release
TARGET ?= client
CPPC ?= g++
BUILD_DIR ?= build

DEBUG_BUILD_DIR = $(BUILD_DIR)/debug
RELEASE_BUILD_DIR = $(BUILD_DIR)/release
OBJ_DIR = obj
DEBUG_OBJ_DIR = $(DEBUG_BUILD_DIR)/$(OBJ_DIR)
RELEASE_OBJ_DIR = $(RELEASE_BUILD_DIR)/$(OBJ_DIR)

CFLAGS_GENERAL = --std=c++23 -Wall -Wextra -Wpedantic
CFLAGS_DEBUG = $(CFLAGS_GENERAL) -g -fsanitize=address,undefined -O0
CFLAGS_RELEASE = $(CFLAGS_GENERAL) -O2

SRCS_GENERAL = src/funcs.cpp src/network.cpp
SRCS_SERVER = $(SRCS_GENERAL) src/server.cpp src/main_server.cpp
SRCS_CLIENT = $(SRCS_GENERAL) src/client.cpp src/main_client.cpp

OBJS_SERVER_DEBUG = $(SRCS_SERVER:src/%.cpp=$(DEBUG_OBJ_DIR)/%.o)
OBJS_CLIENT_DEBUG = $(SRCS_CLIENT:src/%.cpp=$(DEBUG_OBJ_DIR)/%.o)
OBJS_SERVER_RELEASE = $(SRCS_SERVER:src/%.cpp=$(RELEASE_OBJ_DIR)/%.o)
OBJS_CLIENT_RELEASE = $(SRCS_CLIENT:src/%.cpp=$(RELEASE_OBJ_DIR)/%.o)

ifeq ($(OS), Windows_NT)
	SUFFIX = .exe
else
	SUFFIX =
endif

client_debug: $(DEBUG_OBJ_DIR) $(OBJS_CLIENT_DEBUG)
	$(CPPC) $(CFLAGS_DEBUG) -o $(DEBUG_BUILD_DIR)/client $(OBJS_CLIENT_DEBUG)

server_debug: $(DEBUG_OBJ_DIR) $(OBJS_SERVER_DEBUG)
	$(CPPC) $(CFLAGS_DEBUG) -o $(DEBUG_BUILD_DIR)/server $(OBJS_SERVER_DEBUG)

client_release: $(RELEASE_OBJ_DIR) $(OBJS_CLIENT_RELEASE)
	$(CPPC) $(CFLAGS_RELEASE) -o $(RELEASE_BUILD_DIR)/client $(OBJS_CLIENT_RELEASE)

server_release: $(RELEASE_OBJ_DIR) $(OBJS_SERVER_RELEASE)
	$(CPPC) $(CFLAGS_RELEASE) -o $(RELEASE_BUILD_DIR)/server $(OBJS_SERVER_RELEASE)

$(DEBUG_OBJ_DIR)/%.o: src/%.cpp $(DEBUG_OBJ_DIR)
	$(CPPC) $(CFLAGS_DEBUG) -c -o $@ $<

$(RELEASE_OBJ_DIR)/%.o: src/%.cpp $(RELEASE_OBJ_DIR)
	$(CPPC) $(CFLAGS_RELEASE) -c -o $@ $<

$(BUILD_DIR)/%:
	mkdir -p $@

.PHONY: debug client_debug server_debug release client_release server_release clean $(TARGET)

debug:
	$(MAKE) $(TARGET)_debug

release:
	$(MAKE) $(TARGET)_release

clean:
	rm -rf build
