IncDir			:= ../../llc/llc ../../llc/llc_engine
Libs			:= llc.a
GccLibs := xkbcommon pthread
Platform := LinuxFB.x64
ProjectName := llc_ide
Configuration	:= Debug
ProjectDir		?= .
SolutionDir		?= $(ProjectDir)/..
LLCExcludeSrc ?= llc_test_core.cpp llc_arduino_string.cpp llc_broker.cpp llc_control_grid.cpp llc_dialog.cpp llc_gui_control_json_expression.cpp llc_gui_json.cpp llc_libc.cpp llc_platform_error.cpp llc_posix.cpp llc_ro_rsw.cpp llc_scene.cpp llc_string_helper.cpp llc_weight.cpp

C_DEFS			:= -DNOMINMAX -DLLC_FRAMEBUFFER -DDEBUG
OPT				:= 0

ifeq ($(DEBUG), 0)
	Configuration	:= Release
	OPT				:= 3
	C_DEFS			:= -DNOMINMAX -DLLC_FRAMEBUFFER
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
EngineSrc	:= llc_celestial_body.cpp llc_engine_orbit.cpp llc_engine_planetary_system.cpp llc_engine_renderbuffer.cpp llc_rigid_body.cpp llc_sun.cpp llc_engine.cpp llc_engine_collision.cpp llc_engine_scene.cpp llc_engine_shader.cpp llc_planetary_system.cpp
EngineObj	:= $(patsubst %.cpp,$(EngineIntDir)/%.o,$(EngineSrc))

$(IntDir)/%.o: %.cpp
	$(CC) $(CFLAGS) -c -o $@ $<

$(EngineIntDir)/%.o: ../../llc/llc_engine/%.cpp
	$(CC) $(CFLAGS) -c -o $@ $<

$(OutDir)/llc.a:
	$(MAKE) -C ../../llc/llc DEBUG=$(DEBUG) FRAMEBUFFER=1 Platform=$(Platform) ExcludeSrc="$(LLCExcludeSrc)" build

build: $(IntDir) $(EngineIntDir) $(OBJ) $(EngineObj) $(LIBS)
	mkdir -p $(OutDir)
	$(CC) $(OBJ) $(EngineObj) $(CFLAGS) -o $(OutDir)/$(ProjectName).bin $(LIBS) $(GCCLIBS)

$(IntDir) $(EngineIntDir):
	mkdir -p $@

.PHONY: build clean

clean:
	rm -rf $(IntDir)





