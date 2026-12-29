ProjectName := llc_file_send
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
SRC := llc_file_send.cpp llc_file_send_protocol.cpp llc_file_send_tree.cpp
OBJ := $(patsubst %.cpp,$(IntDir)/%.o,$(SRC))

build: $(OutDir)/$(ProjectName).bin

$(OutDir)/$(ProjectName).bin: $(OBJ) ../../$(Platform).$(Configuration)/llc.a
	mkdir -p $(OutDir)
	$(CC) $(CFLAGS) -static -o $@ $^ $(GCCLIBS)

$(IntDir)/%.o: %.cpp $(IntDir)/%.d
	mkdir -p $(IntDir)
	$(CC) $(CFLAGS) -MMD -MP -MF $(IntDir)/$*.d -c -o $@ $<

$(IntDir)/%.d: %.cpp
	mkdir -p $(IntDir)
	$(CC) $(CFLAGS) -MM -MP -MT $(IntDir)/$*.o -MF $@ $<

-include $(OBJ:.o=.d)

.PHONY: build
