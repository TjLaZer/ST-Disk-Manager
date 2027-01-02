# ST Disk Manager by TjLaZer 2026 - builds with MinGW-w64 (make) on Linux or MSYS2
CROSS ?= i686-w64-mingw32-
B ?= build
T = third_party
INC = -I$(T)/ancient/api -I$(T)/ancient/api/ancient -I$(T)/ancient/src -I$(T)/miniz -I$(T)/lhasa/public -I$(T)/lhasa
COMMON = -O2 -ffunction-sections -fdata-sections $(INC) $(EXTRA)
CXXFLAGS = -std=c++20 $(COMMON)
LIBSRC = $(wildcard $(T)/ancient/src/*.cpp $(T)/ancient/src/common/*.cpp)
# lhasa includes its decoder templates itself
LHA = $(filter-out %/lh_new_decoder.c %/tree_decode.c %/bit_stream_reader.c %/pma_common.c,$(wildcard $(T)/lhasa/*.c))
ENG = src/disk.cpp src/disasm.cpp src/media.cpp src/pack.cpp src/crunch.cpp src/floppy.cpp src/bootmenu.cpp src/extras.cpp src/st/stcode.c src/st/stmake.c src/st/stview.c
GUI = src/gui.cpp src/dialogs.cpp src/art.cpp src/winui.cpp
o = $(patsubst %,$(B)/%.o,$(1))
ENGINE = $(call o,$(ENG) $(LIBSRC) $(LHA) $(wildcard $(T)/miniz/*.c))

all: STDiskManager.exe
STDiskManager.exe: $(ENGINE) $(call o,$(GUI)) $(B)/app.res.o
	$(CROSS)g++ -municode -mwindows -static -s -Wl,--gc-sections -o $@ $^ -lgdiplus -lcomctl32 -lcomdlg32 -lole32 -loleaut32 -luuid -lshell32 -lshlwapi -lwinmm -lgdi32
engine: $(B)/engine.a
$(B)/engine.a: $(ENGINE)
	$(CROSS)ar rcs $@ $^
$(B)/app.res.o: src/app.rc src/resource.h src/app.ico src/app.manifest
	@mkdir -p $(@D)
	$(CROSS)windres -c 65001 -Isrc $< $@
$(B)/src/st/%.c.o: src/st/%.c $(wildcard src/st/*)
	@mkdir -p $(@D)
	$(CROSS)gcc $(COMMON) -w -fno-strict-aliasing -c $< -o $@
$(B)/%.cpp.o: %.cpp $(wildcard src/*.h) src/st/cfg.h
	@mkdir -p $(@D)
	$(CROSS)g++ $(CXXFLAGS) -c $< -o $@
$(B)/%.c.o: %.c
	@mkdir -p $(@D)
	$(CROSS)gcc $(COMMON) -c $< -o $@
clean:
	rm -rf $(B) STDiskManager.exe
.PHONY: all engine clean
