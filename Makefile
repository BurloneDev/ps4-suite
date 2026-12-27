# PS4 Suite. Requiere OO_PS4_TOOLCHAIN, clang y lld.
#   make patches incluye la base de parches en la app (opcional)
#   make        compila eboot.bin y genera el .pkg
#   make test   pruebas de PC de la logica
#   make preview pantallas de ejemplo
TITLE      := PS4 Suite
VERSION    := 01.04
TITLE_ID   := SUIT00001
CONTENT_ID := IV0000-$(TITLE_ID)_00-PS4SUITE00000000

TOOLCHAIN  := $(OO_PS4_TOOLCHAIN)
BIN        := $(TOOLCHAIN)/bin/linux
SAMPLE     := $(TOOLCHAIN)/samples/hello_world
# PkgTool.Core es .NET y falla si el sistema no tiene ICU.
export DOTNET_SYSTEM_GLOBALIZATION_INVARIANT := 1

LIBS     := -lc -lkernel -lc++ -lSDL2 -lSceVideoOut -lSceAudioOut -lScePad -lSceUserService \
            -lSceSystemService -lSceSysmodule
CXXFLAGS := --target=x86_64-pc-freebsd12-elf -fPIC -funwind-tables -std=gnu++17 -O2 \
            -Wall -Wextra -Iinclude -isysroot $(TOOLCHAIN) \
            -isystem $(TOOLCHAIN)/include/c++/v1 -isystem $(TOOLCHAIN)/include
LDFLAGS  := -m elf_x86_64 -pie --script $(TOOLCHAIN)/link.x --eh-frame-hdr \
            -L$(TOOLCHAIN)/lib $(LIBS) $(TOOLCHAIN)/lib/crt1.o
OBJS     := $(patsubst src/%.cpp,build/%.o,$(wildcard src/*.cpp)) build/tinyxml2.o
MODULES  := sce_module/libc.prx sce_module/libSceFios2.prx
FILES    := eboot.bin sce_sys/about/right.sprx sce_sys/param.sfo sce_sys/icon0.png $(MODULES)
SFO      := $(BIN)/PkgTool.Core sfo_setentry sce_sys/param.sfo

.PHONY: all patches test preview clean check-env
.SECONDARY:
all: check-env $(CONTENT_ID).pkg

patches:
	tools/get_patches.sh

# Sin "make patches" la app se compila sin parches y se importan por USB.
assets/patches.bin:
	touch $@

check-env:
	@test -n "$(TOOLCHAIN)" || { echo "Falta definir OO_PS4_TOOLCHAIN"; exit 1; }

$(CONTENT_ID).pkg: pkg.gp4
	$(BIN)/PkgTool.Core pkg_build $< .

pkg.gp4: $(FILES)
	$(BIN)/create-gp4 -out $@ --content-id=$(CONTENT_ID) --files "$(FILES)"

sce_module/%.prx: $(SAMPLE)/sce_module/%.prx
	@mkdir -p $(@D)
	cp $< $@

sce_sys/about/right.sprx: $(SAMPLE)/sce_sys/about/right.sprx
	@mkdir -p $(@D)
	cp $< $@

sce_sys/param.sfo: Makefile
	$(BIN)/PkgTool.Core sfo_new $@
	$(SFO) APP_TYPE --type Integer --maxsize 4 --value 1
	$(SFO) APP_VER --type Utf8 --maxsize 8 --value '$(VERSION)'
	$(SFO) ATTRIBUTE --type Integer --maxsize 4 --value 0
	$(SFO) CATEGORY --type Utf8 --maxsize 4 --value 'gd'
	$(SFO) CONTENT_ID --type Utf8 --maxsize 48 --value '$(CONTENT_ID)'
	$(SFO) DOWNLOAD_DATA_SIZE --type Integer --maxsize 4 --value 0
	$(SFO) SYSTEM_VER --type Integer --maxsize 4 --value 0
	$(SFO) TITLE --type Utf8 --maxsize 128 --value '$(TITLE)'
	$(SFO) TITLE_ID --type Utf8 --maxsize 12 --value '$(TITLE_ID)'
	$(SFO) VERSION --type Utf8 --maxsize 8 --value '$(VERSION)'

eboot.bin: $(OBJS)
	ld.lld $(OBJS) -o build/app.elf $(LDFLAGS)
	$(BIN)/create-fself -in=build/app.elf -out=build/app.oelf --eboot "eboot.bin" --paid 0x3800000000000011

build/%.o: src/%.cpp $(wildcard include/*.h)
	@mkdir -p build
	clang++ $(CXXFLAGS) -c -o $@ $<

build/patch_bundle.o: assets/patches.bin assets/game_patch.prx assets/fliprate_remover.prx

build/tinyxml2.o: third_party/tinyxml2.cpp third_party/tinyxml2.h
	@mkdir -p build
	clang++ $(CXXFLAGS) -c -o $@ $<

# Todo menos lo que solo existe en la consola.
PC_SRC := $(filter-out src/main.cpp src/%_ps4.cpp,$(wildcard src/*.cpp)) third_party/tinyxml2.cpp \
          tests/files_posix.cpp tests/os_posix.cpp
PC_OBJ := $(patsubst %.cpp,build/pc/%.o,$(PC_SRC))
TESTS  := fan_control_test thermal_test fps_test perf_test tools_test pad_test suite_test
PC_CXX := $(CXX) -std=c++17 -g -O1 -fsanitize=address,undefined -Wall -Wextra -Iinclude

build/pc/%.o: %.cpp $(wildcard include/*.h)
	@mkdir -p $(@D)
	$(PC_CXX) -c $< -o $@

build/pc/src/patch_bundle.o: assets/patches.bin assets/game_patch.prx assets/fliprate_remover.prx

build/pc/%: tests/%.cpp $(PC_OBJ)
	$(PC_CXX) $^ -o $@

test: $(TESTS:%=build/pc/%)
	@for t in $^; do echo "$$t"; ./$$t || exit 1; done

# Dibuja las pantallas con datos simulados en build/*.ppm.
preview: build/pc/preview
	./$<

clean:
	rm -rf build eboot.bin pkg.gp4 $(CONTENT_ID).pkg sce_sys/param.sfo sce_sys/about sce_module
