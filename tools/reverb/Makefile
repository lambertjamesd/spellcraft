# Previews the in game reverb on the sounds in the assets folder
#
#   make        build the tool
#   make run    build and start it
#
# On Ubuntu this needs: sudo apt install libgtk-3-dev libpulse-dev

PROJECT_ROOT := $(abspath ../..)
AUDIO_DIR := $(PROJECT_ROOT)/src/audio
BUILD_DIR := build
TARGET := $(BUILD_DIR)/reverb_preview
PACKAGES := gtk+-3.0 libpulse-simple

CFLAGS += -std=gnu17 -O2 -g -Wall -MMD -pthread -I$(AUDIO_DIR)
CFLAGS += -DPROJECT_ROOT='"$(PROJECT_ROOT)"' $(shell pkg-config --cflags $(PACKAGES))
LDLIBS += $(shell pkg-config --libs $(PACKAGES)) -lm

# reverb.o is built from the game's source, not a copy
OBJS := $(addprefix $(BUILD_DIR)/,main.o player.o wav.o reverb.o)

all: $(TARGET)

run: $(TARGET)
	./$(TARGET)

$(TARGET): $(OBJS)
	$(CC) -pthread -o $@ $^ $(LDLIBS)

$(BUILD_DIR)/reverb.o: $(AUDIO_DIR)/reverb.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD_DIR)/%.o: %.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD_DIR):
	mkdir -p $@

clean:
	rm -rf $(BUILD_DIR)

.PHONY: all run clean

-include $(OBJS:.o=.d)
