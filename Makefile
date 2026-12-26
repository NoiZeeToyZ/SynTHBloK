# SynTHBloK by NoiZee ToyZ: a VCV Rack 2 plugin.  make / make dist / make install  (RACK_DIR = your Rack SDK)
RACK_DIR ?= ../..
SOURCES += src/plugin.cpp src/SynTHBloKBackdrop.cpp src/SynTHBloKBlank.cpp src/BloKMaster.cpp src/ModulePictures.cpp src/SynTHBloKFXModule.cpp src/SynTHBloKClokworx.cpp src/SynTHBloKDualFilter.cpp src/SynTHBloKEcho.cpp src/SynTHBloKEuclid.cpp src/SynTHBloKGlitchEcho.cpp src/SynTHBloKGrainForge.cpp src/SynTHBloKGrit.cpp src/SynTHBloKJamProbe.cpp src/SynTHBloKKick.cpp src/SynTHBloKLoop.cpp src/SynTHBloKJam.cpp src/SynTHBloKMatrix8.cpp src/SynTHBloKMix24.cpp src/SynTHBloKMix8.cpp src/SynTHBloKMix12.cpp src/SynTHBloKMorph.cpp src/NoizeeFlagshipFilter.cpp src/SynTHBloKPlayer.cpp src/NztSafeBox.c src/SynTHBloKPlayerView.cpp src/SynTHBloKPoly.cpp src/SynTHBloKPulse.cpp src/SynTHBloK.cpp src/SynTHBloKFilter.cpp src/SynTHBloKSnareHat.cpp src/SynTHBloKStereo.cpp src/SynTHBloKSymphonics.cpp
DISTRIBUTABLES += res LICENSE.txt
# Windows: put winpthread inside plugin.dll (new MSYS2 compilers otherwise need a newer libwinpthread than Rack 2.6 ships)
ifeq ($(OS),Windows_NT)
LDFLAGS += -Wl,-Bstatic -lwinpthread -Wl,-Bdynamic
endif
NZTPY := vendor/micropython_embed
NZTPY_C := $(filter-out %/embed_util.c %/mphalport.c,$(wildcard $(NZTPY)/py/*.c $(NZTPY)/extmod/*.c $(NZTPY)/shared/runtime/*.c $(NZTPY)/port/*.c))
SOURCES += $(NZTPY_C)
NZTPY_FLAGS := -std=gnu99 -w -DNDEBUG -fno-fast-math -fno-unsafe-math-optimizations -fno-finite-math-only -fno-strict-aliasing -I$(NZTPY) -I$(NZTPY)/port -Ivendor/nztpy
include $(RACK_DIR)/plugin.mk
$(patsubst %,build/%.o,$(NZTPY_C) src/NztSafeBox.c): CFLAGS += $(NZTPY_FLAGS)
