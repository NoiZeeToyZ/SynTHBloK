RACK_DIR ?= ../..
SOURCES += src/plugin.cpp src/SynTHBloKBackdrop.cpp src/SynTHBloKBlank.cpp src/BloKMaster.cpp src/ModulePictures.cpp src/SynTHBloKFXModule.cpp src/SynTHBloKClokworx.cpp src/SynTHBloKDualFilter.cpp src/SynTHBloKEcho.cpp src/SynTHBloKEuclid.cpp src/SynTHBloKGlitchEcho.cpp src/SynTHBloKGrainForge.cpp src/SynTHBloKGrit.cpp src/SynTHBloKJamProbe.cpp src/SynTHBloKKick.cpp src/SynTHBloKLoop.cpp src/SynTHBloKJam.cpp src/SynTHBloKMatrix8.cpp src/SynTHBloKMix24.cpp src/SynTHBloKMix8.cpp src/SynTHBloKMix12.cpp src/SynTHBloKMorph.cpp src/NoizeeFlagshipFilter.cpp src/SynTHBloKPlayer.cpp src/SynTHBloKPlayerView.cpp src/SynTHBloKPoly.cpp src/SynTHBloKPulse.cpp src/SynTHBloK.cpp src/SynTHBloKFilter.cpp src/SynTHBloKSnareHat.cpp src/SynTHBloKStereo.cpp src/SynTHBloKSymphonics.cpp
DISTRIBUTABLES += res LICENSE.txt
ifeq ($(OS),Windows_NT)
LDFLAGS += -Wl,-Bstatic -lwinpthread -Wl,-Bdynamic
endif
include $(RACK_DIR)/plugin.mk
