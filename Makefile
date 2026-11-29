# SynTHBloK by NoiZee ToyZ: a VCV Rack 2 plugin.  make / make dist / make install  (RACK_DIR = your Rack SDK)
RACK_DIR ?= ../..
SOURCES += src/plugin.cpp src/SynTHBloKBlank.cpp src/BloKMaster.cpp src/ModulePictures.cpp src/SynTHBloKFXModule.cpp src/SynTHBloKDualFilter.cpp src/SynTHBloKEuclid.cpp src/SynTHBloKGrainForge.cpp src/SynTHBloKJamProbe.cpp src/SynTHBloKKick.cpp src/SynTHBloKJam.cpp src/SynTHBloKMatrix8.cpp src/SynTHBloKMix24.cpp src/SynTHBloKMix8.cpp src/SynTHBloKMix12.cpp src/NoizeeFlagshipFilter.cpp src/SynTHBloKPlayer.cpp src/SynTHBloKPlayerView.cpp src/SynTHBloKPoly.cpp src/SynTHBloKPulse.cpp src/SynTHBloK.cpp src/SynTHBloKFilter.cpp src/SynTHBloKSnareHat.cpp src/SynTHBloKStereo.cpp
DISTRIBUTABLES += res LICENSE.txt
# Windows: put winpthread inside plugin.dll (new MSYS2 compilers otherwise need a newer libwinpthread than Rack 2.6 ships)
ifeq ($(OS),Windows_NT)
LDFLAGS += -Wl,-Bstatic -lwinpthread -Wl,-Bdynamic
endif
include $(RACK_DIR)/plugin.mk
