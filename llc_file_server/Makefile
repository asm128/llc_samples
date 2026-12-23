ProjectName := llc_file_server
Platform := LinuxFB.x64
Configuration := Debug
DEBUG ?= 1
CC := g++
GccLibs ?= z m pthread

ifeq ($(DEBUG),0)
Configuration := Release
OPT := 3
C_DEFS := -DNOMINMAX -DLLC_FRAMEBUFFER
else
OPT := 0
C_DEFS := -DNOMINMAX -DLLC_FRAMEBUFFER -DDEBUG
endif

OutDir := ../../$(Platform).$(Configuration)
IntDir := ../../obj/$(Platform).$(Configuration)/$(ProjectName)
CFLAGS := -std=c++20 -Wall -fpermissive -O$(OPT) $(C_DEFS) -I../../llc/llc
GCCLIBS := $(patsubst %,-l%,$(GccLibs))

build: $(OutDir)/$(ProjectName).bin

$(OutDir)/$(ProjectName).bin: $(IntDir)/$(ProjectName).o ../../$(Platform).$(Configuration)/llc.a
	mkdir -p $(OutDir)
	$(CC) $(CFLAGS) -static -o $@ $^ $(GCCLIBS)

$(IntDir)/$(ProjectName).o: $(ProjectName).cpp $(IntDir)/$(ProjectName).d
	mkdir -p $(IntDir)
	$(CC) $(CFLAGS) -MMD -MP -MF $(IntDir)/$(ProjectName).d -c -o $@ $<

$(IntDir)/$(ProjectName).d: $(ProjectName).cpp
	mkdir -p $(IntDir)
	$(CC) $(CFLAGS) -MM -MP -MT $(IntDir)/$(ProjectName).o -MF $@ $<

-include $(IntDir)/$(ProjectName).d

.PHONY: build
