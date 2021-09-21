include ../test_defines.mk

TARGET = run_test
TARGET_MODULE = ../dummy_module/dummy_module.so
SOURCES += $(wildcard ./*.c)
OBJECTS = $(addprefix $(OBJDIR)/,$(notdir $(SOURCES:.c=.o))) 

include ../test_targets.mk
