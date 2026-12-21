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
LLCExcludeSrc ?= llc_arduino_string.cpp llc_bitmap_file.cpp llc_broker.cpp llc_cgi.cpp llc_cgi_main.cpp llc_cgi_module.cpp llc_cgi_runtime.cpp llc_component_scene.cpp llc_component_scene_draw.cpp llc_control_grid.cpp llc_datatype.cpp llc_dialog.cpp llc_error.cpp llc_framework_module.cpp llc_geometry_draw.cpp llc_gltf.cpp llc_gui_checkbox.cpp llc_gui_control.cpp llc_gui_control_json.cpp llc_gui_control_json_expression.cpp llc_gui_input.cpp llc_gui_json.cpp llc_gui_layout.cpp llc_gui_model.cpp llc_gui_render.cpp llc_gui_system.cpp llc_gui_theme.cpp llc_header_checkingg.cpp llc_http_client.cpp llc_https_client.cpp llc_i2c.cpp llc_libc.cpp llc_mapblock.cpp llc_platform_error.cpp llc_posix.cpp llc_ro_rsw.cpp llc_rsa.cpp llc_scene.cpp llc_spi.cpp llc_string_helper.cpp llc_string_time.cpp llc_test_core.cpp llc_voxel_geometry.cpp llc_weight.cpp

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

$(IntDir)/%.o: %.cpp
	$(CC) $(CFLAGS) -c -o $@ $<

$(EngineIntDir)/%.o: ../../llc/llc_engine/%.cpp
	$(CC) $(CFLAGS) -c -o $@ $<

$(OutDir)/llc.a: FORCE
	$(MAKE) -C ../../llc/llc DEBUG=$(DEBUG) FRAMEBUFFER=$(FRAMEBUFFER) Platform=$(Platform) ExcludeSrc="$(LLCExcludeSrc)" build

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





