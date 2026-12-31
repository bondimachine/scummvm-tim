MODULE := engines/tim

MODULE_OBJS = \
	anm.o \
	board.o \
	console.o \
	decompress.o \
	dialogs.o \
	diploma.o \
	font.o \
	gfx.o \
	gfx2.o \
	goals.o \
	hands.o \
	image.o \
	interface.o \
	intro.o \
	kinds.o \
	later.o \
	level.o \
	machine.o \
	maths.o \
	metaengine.o \
	palm.o \
	palmdata.o \
	palmsim.o \
	palmui.o \
	panels.o \
	parts2.o \
	parts3.o \
	password.o \
	physics.o \
	resource.o \
	ropes.o \
	saveload.o \
	screens.o \
	setups.o \
	shapes.o \
	sim.o \
	sim2.o \
	sound.o \
	tall.o \
	tim.o \
	touch.o \
	workbench.o \
	workbench1.o \
	workbench2.o

# This module can be built as a plugin
ifeq ($(ENABLE_TIM), DYNAMIC_PLUGIN)
PLUGIN := 1
endif

# Include common rules
include $(srcdir)/rules.mk

# Detection objects
DETECT_OBJS += $(MODULE)/detection.o
