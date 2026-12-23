IncDir			:= ../../llc/llc ../../llc/llc_engine
Libs			:= llc.a
FRAMEBUFFER ?= 1
STATIC_LINK ?= $(FRAMEBUFFER)
ifeq ($(FRAMEBUFFER), 1)
GccLibs := xkbcommon xml2 lzma z m pthread
Platform := LinuxFB.x64
BackendDef := -DLLC_FRAMEBUFFER
else
GccLibs := xcb xcb-image xkbcommon-x11 xkbcommon pthread
Platform := Linux.x64
BackendDef := -DLLC_XCB
endif
ProjectName := llc_ide
Configuration	:= Debug
ProjectDir		?= .
SolutionDir		?= $(ProjectDir)/..

C_DEFS			:= -DNOMINMAX $(BackendDef) -DDEBUG
OPT				:= 0

ifeq ($(DEBUG), 0)
	Configuration	:= Release
	OPT				:= 3
	C_DEFS			:= -DNOMINMAX $(BackendDef)
endif

OutDir		:= $(SolutionDir)/../$(Platform).$(Configuration)
IntDir		:= $(SolutionDir)/../obj/$(Platform).$(Configuration)/$(ProjectName)
EngineIntDir	:= $(IntDir)/llc_engine

LIBS		:= $(patsubst %, $(OutDir)/%, $(Libs))
GCCLIBS		:= $(patsubst %, -l%, $(GccLibs))
INCDIR		:= $(patsubst %,-I%,$(IncDir))

CFLAGS		:= -std=c++20 -Wall -fpermissive -Wno-changes-meaning -O$(OPT) $(C_DEFS) $(INCDIR)
CC			:= g++

OBJ := $(IntDir)/llc_ide.o $(IntDir)/llc_ide_common.o
EngineSrc	:=
EngineObj	:= $(patsubst %.cpp,$(EngineIntDir)/%.o,$(EngineSrc))

$(IntDir)/%.o: %.cpp $(IntDir)/%.d
	$(CC) $(CFLAGS) -MMD -MP -MF $(IntDir)/$*.d -c -o $@ $<

$(IntDir)/%.d: %.cpp
	mkdir -p $(IntDir)
	$(CC) $(CFLAGS) -MM -MP -MT $(IntDir)/$*.o -MF $@ $<

$(EngineIntDir)/%.o: ../../llc/llc_engine/%.cpp
	$(CC) $(CFLAGS) -c -o $@ $<

-include $(OBJ:.o=.d)

$(OutDir)/llc.a: FORCE
	$(MAKE) -C ../../llc/llc DEBUG=$(DEBUG) FRAMEBUFFER=$(FRAMEBUFFER) Platform=$(Platform) build

.PHONY: FORCE

build: $(IntDir) $(EngineIntDir) $(OBJ) $(EngineObj) $(LIBS)
	mkdir -p $(OutDir)
	$(CC) $(OBJ) $(EngineObj) $(CFLAGS) $(if $(filter 1,$(STATIC_LINK)),-static) -o $(OutDir)/$(ProjectName).bin $(LIBS) $(GCCLIBS)
	cp ../../llc/llc/llc_config.json $(OutDir)/llc_config.json

$(IntDir) $(EngineIntDir):
	mkdir -p $@

.PHONY: build clean

clean:
	rm -rf $(IntDir)





