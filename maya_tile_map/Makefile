# Build from this directory with: make -j4 DEBUG=0 FRAMEBUFFER=0 build
# Override LLCRoot and BuildRoot to select a different LLC checkout or output tree.
LLCRoot          ?= ../../llc
LLCRootAbs       := $(abspath $(LLCRoot))
LLCSrcDir        := $(LLCRootAbs)/llc
EngineSrcDir     := $(LLCRootAbs)/llc_engine

DEBUG            ?= 0
FRAMEBUFFER      ?= 0
BuildRoot        ?= $(abspath ../../../../builds/maya_tile_map)
Platform         := Linux.x64
Configuration    := Release
Optimization     := -O3 -DNDEBUG
ifeq ($(DEBUG), 1)
    Configuration := Debug
    Optimization  := -O0 -DDEBUG
endif

ifneq ($(FRAMEBUFFER), 0)
    $(error maya_tile_map builds for LLC_XCB; FRAMEBUFFER must be 0)
endif

BaseDir          := $(BuildRoot)/$(Platform).$(Configuration)
OutDir           := $(BaseDir)/out
LibDir           := $(BaseDir)/lib
ObjDir           := $(BaseDir)/obj
LLCObjDir        := $(ObjDir)/llc
AppObjDir        := $(ObjDir)/maya_tile_map
EngineObjDir     := $(ObjDir)/llc_engine
LLCLib           := $(LibDir)/llc.a
Target           := $(OutDir)/maya_tile_map.bin

CXX              := g++
CXXFLAGS         := -std=c++20 -Wall -fpermissive -Wno-changes-meaning -Wno-invalid-constexpr $(Optimization) -pthread
CPPFLAGS         := -DNOMINMAX -DLLC_XCB -I$(LLCSrcDir) -I$(EngineSrcDir)
LDLIBS           := -lxcb -lxcb-image -lxkbcommon -lxkbcommon-x11 -pthread

AppSrc           := fixtures.cpp engine_scene.cpp editor_sprite.cpp terrain_mesh.cpp maya_tile_map.cpp
EngineSrc        := llc_engine.cpp llc_engine_scene.cpp llc_engine_shader.cpp llc_engine_renderbuffer.cpp llc_engine_collision.cpp llc_engine_animation.cpp llc_engine_frustum.cpp llc_rigid_body.cpp
AppObj           := $(patsubst %.cpp,$(AppObjDir)/%.o,$(AppSrc))
EngineObj        := $(patsubst %.cpp,$(EngineObjDir)/%.o,$(EngineSrc))
LLCSources       := $(wildcard $(LLCSrcDir)/*.cpp) $(wildcard $(LLCSrcDir)/*.h)

.PHONY: build objects
build: $(Target)
objects: $(AppObj) $(EngineObj)

$(Target): $(AppObj) $(EngineObj) $(LLCLib) | $(OutDir)
	$(CXX) $(CXXFLAGS) -o $@ $(AppObj) $(EngineObj) $(LLCLib) $(LDLIBS)

$(LLCLib): $(LLCSources) $(LLCSrcDir)/Makefile | $(LibDir) $(LLCObjDir)
	$(MAKE) -C $(LLCSrcDir) DEBUG=$(DEBUG) FRAMEBUFFER=0 Platform=$(Platform) OutDir=$(LibDir) IntDir=$(LLCObjDir) ExcludeSrc="llc_test_core.cpp" build

$(AppObjDir)/%.o: %.cpp | $(AppObjDir)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c -o $@ $<

$(EngineObjDir)/%.o: $(EngineSrcDir)/%.cpp | $(EngineObjDir)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c -o $@ $<

$(OutDir) $(LibDir) $(LLCObjDir) $(AppObjDir) $(EngineObjDir):
	mkdir -p $@

-include $(AppObj:.o=.d) $(EngineObj:.o=.d)
