MODULE := engines/tim

MODULE_OBJS = \
	console.o \
	gfx.o \
	goals.o \
	image.o \
	level.o \
	decompress.o \
	metaengine.o \
	physics.o \
	resource.o \
	shapes.o \
	sim.o \
	sound.o \
	tim.o

# This module can be built as a plugin
ifeq ($(ENABLE_TIM), DYNAMIC_PLUGIN)
PLUGIN := 1
endif

# Include common rules
include $(srcdir)/rules.mk

# Detection objects
DETECT_OBJS += $(MODULE)/detection.o
