# PowerPlay — builds on Haiku and on Linux with Cosmoe from the same sources.
# Generic beos-app-platforms template: fill in SRCS, the extra LIBS, and the
# test target; keep the platform branches as they are.
#
#   make          -> ./PowerPlay
#   make test     -> host-side unit tests (any OS, no Haiku API needed)
#   make install  -> copies the app to your apps folder
#
# Contract the packaging scripts rely on:
#   - `make` leaves the binary at ./$(NAME) and the compiled resources at
#     obj/$(NAME).rsrc (Haiku) or obj/$(NAME).rsrc.o (Cosmoe);
#   - CXXFLAGS/LDFLAGS from the command line ADD to ours (override +=);
#   - COSMOE_ROOT selects the Cosmoe install;
#   - HAIKU_CROSS=1 (with tools/haiku-arm64's env.sh sourced) cross-compiles for
#     Haiku arm64;
#   - with pkg-config's vos (VitruvianOS, or tools/vos-sdk's env.sh) it builds for
#     VitruvianOS, with media2 (packaging/build-deb.sh makes the .deb).

NAME     := PowerPlay
RDEF     := PowerPlay.rdef
CXX      ?= g++
CXXFLAGS ?= -O2 -g
override CXXFLAGS += -std=c++17 -Wall -Wno-multichar
UNAME    := $(shell uname -s)
COSMOE_ROOT ?= /usr
ifeq ($(HAIKU_CROSS)$(filter Haiku,$(UNAME)),)
VOS := $(shell pkg-config --exists vos 2>/dev/null && echo 1)
endif

# All .cpp files, with their directories. Header dirs go in INCLUDES.
CORE_SRCS := src/core/VUMeter.cpp src/core/PlayHead.cpp src/core/Playlist.cpp \
             src/core/Equalizer.cpp src/core/Icy.cpp \
             src/core/Archive.cpp src/core/WinampSkin.cpp src/core/AudioTags.cpp
SRCS     := $(CORE_SRCS) src/app/App.cpp src/app/Controls.cpp \
            src/app/DeskbarVU.cpp src/app/EqualizerWindow.cpp \
            src/app/LibraryWindow.cpp \
            src/app/Player.cpp src/app/PlayerWindow.cpp \
            src/app/PlaylistWindow.cpp src/app/SkinPanels.cpp \
            src/app/SkinWindow.cpp \
            src/app/Skins.cpp src/app/Stations.cpp src/app/TourWindow.cpp \
            src/app/UrlWindow.cpp src/app/VUView.cpp
INCLUDES := src/core src/app
# Libraries beyond the Haiku API (same on every platform), e.g. -lsqlite3 -lcrypto.
# (BColumnListView is a static library on Haiku, in libbe in Hokku.)
# An app that uses B_TRANSLATE needs -llocalestub (Haiku and Hokku both ship it).
APP_LIBS := -lmedia -lz
# Files the .rdef imports (icons, PNG resources), so changing one rebuilds
RSRC_DEPS := data/PowerStation.wsz

override CXXFLAGS += $(addprefix -I,$(INCLUDES))

ifneq ($(HAIKU_CROSS),)
  # Haiku arm64, cross-compiled on Linux: . <work>/env.sh from
  # tools/haiku-arm64/make-sysroot.sh, then make HAIKU_CROSS=1
  PLATFORM     := Haiku
  override CXXFLAGS += $(HAIKU_CROSS_CFLAGS)
  override LDFLAGS  += $(HAIKU_CROSS_LDFLAGS)
  SRCS         += src/app/HttpStream.cpp
  override CXXFLAGS += \
                 -I$(HAIKU_ARM64_SYSROOT)/develop/headers/private/netservices2
  override CXXFLAGS += \
                 -I$(HAIKU_ARM64_SYSROOT)/develop/headers/private/shared
  LIBS         := -lbe -ltracker -ltranslation -lnetwork -lcolumnlistview \
                  -lnetservices2 -lbnetapi -lshared $(APP_LIBS)
  RESOURCES     = rc -o obj/$(NAME).rsrc $(RDEF) && xres -o $@ obj/$(NAME).rsrc
else ifeq ($(UNAME),Haiku)
  PLATFORM     := Haiku
  # Radio over HTTP(S): netservices2 is a static library with private headers
  SRCS         += src/app/HttpStream.cpp
  # BJson (SomaFM's channel list): libshared, private headers too
  override CXXFLAGS += -I/boot/system/develop/headers/private/netservices2 \
                 -I/boot/system/develop/headers/private/shared
  LIBS         := -lbe -ltracker -ltranslation -lnetwork -lcolumnlistview \
                  -lnetservices2 -lbnetapi -lshared $(APP_LIBS)
  INSTALL_DIR  := $(shell finddir B_USER_NONPACKAGED_DIRECTORY)/apps
  RESOURCES     = rc -o obj/$(NAME).rsrc $(RDEF) && xres -o $@ obj/$(NAME).rsrc
else ifneq ($(VOS),)
  # VitruvianOS: the Haiku API on Linux, with media2 for the Media Kit
  PLATFORM     := VOS
  # V\OS keeps BAboutWindow's and BColumnListView's headers private: the SDK's
  # VOS_PRIVATE (tools/vos-sdk), /system/develop/headers/private on V\OS itself
  VOS_PRIVATE ?= /system/develop/headers/private
  override CXXFLAGS += $(shell pkg-config --cflags vos) -DAPP_VOS -fPIC \
                 -I$(VOS_PRIVATE)/interface -Wno-deprecated-copy
  # --export-dynamic, as Haiku links apps: Deskbar instantiates the meter
  # replicant from the app
  LIBS         := $(shell pkg-config --libs vos) -ltracker -ltranslation \
                  -lmedia2 -lz -Wl,--export-dynamic
  INSTALL_DIR  := $(HOME)/config/non-packaged/apps
  # V\OS keeps the signature both as resources and as attributes; its
  # resource tools need absolute paths (build-deb.sh ships the attributes,
  # which dpkg doesn't keep).
  RESOURCES     = rc -o $(CURDIR)/obj/$(NAME).rsrc $(CURDIR)/$(RDEF) \
                  && xres -o $(CURDIR)/$@ $(CURDIR)/obj/$(NAME).rsrc \
                  && resattr -O -o $(CURDIR)/$@ $(CURDIR)/obj/$(NAME).rsrc
else ifneq ($(wildcard $(COSMOE_ROOT)/include/os/app/Application.h),)
  # Plain Linux with Cosmoe (the Haiku API as a library on X11/Wayland)
  PLATFORM    := Cosmoe
  # Haiku's compiler also searches os/add-ons/graphics (Accelerant.h)
  COSMOE_DIRS := config os os/add-ons/graphics os/app os/game os/interface \
                 os/kernel os/locale \
                 os/media os/net os/storage os/support os/translation \
                 os/be_apps/Tracker private/interface private/shared \
                 private/support posix
  override CXXFLAGS += -I$(COSMOE_ROOT)/include \
                 $(addprefix -I$(COSMOE_ROOT)/include/,$(COSMOE_DIRS)) \
                 -DAPP_COSMOE -fPIC
  # libbe finds Cosmoe's add-ons and data next to itself, so the AppImage
  # (bin/App + lib/) works wherever it is mounted.
  COSMOE_RPATH ?= $$ORIGIN/../lib
  # --export-dynamic, as Haiku links apps: archived objects (replicants)
  # are instantiated by looking up Class::Instantiate() in the app.
  # Radio over HTTP(S), as on Haiku: netservices2 and Hokku's streaming
  # BMediaFile
  SRCS        += src/app/HttpStream.cpp
  override CXXFLAGS += -I$(COSMOE_ROOT)/include/private/netservices2
  LIBS        := -L$(COSMOE_ROOT)/lib -lbe -ltracker -lnetservices2 \
                 -lbnetapi $(APP_LIBS) \
                 -Wl,-rpath,'$(COSMOE_RPATH)' -Wl,--export-dynamic
  INSTALL_DIR := $(HOME)/.local/bin
  # Cosmoe reads resources from a .cosmoe_rsrc section linked into the app
  EXTRA_OBJS  := obj/$(NAME).rsrc.o
  RESOURCES    = true
else
  PLATFORM     := none
endif

OBJS := $(patsubst %.cpp,obj/%.o,$(SRCS))

ifeq ($(PLATFORM),VOS)
all: check-platform $(NAME) obj/PowerPlayDeskbar

# The Deskbar meter, an add-on of its own (/system/add-ons/PowerPlay):
# V\OS's Deskbar can't load the app as one. --no-undefined: a missing
# symbol fails here, not in Deskbar.
obj/PowerPlayDeskbar: src/app/DeskbarVU.cpp src/app/VUView.cpp \
		src/core/VUMeter.cpp $(wildcard src/app/*.h src/core/*.h)
	@mkdir -p obj
	$(CXX) $(CXXFLAGS) -shared -o $@ src/app/DeskbarVU.cpp \
		src/app/VUView.cpp src/core/VUMeter.cpp $(LDFLAGS) -Wl,--no-undefined \
		$(shell pkg-config --libs vos)
else
all: check-platform $(NAME)
endif

check-platform:
ifeq ($(PLATFORM),none)
	@echo "$(NAME) needs Haiku, VitruvianOS, or Linux with Cosmoe."
	@echo "Linux: Cosmoe installed under COSMOE_ROOT=$(COSMOE_ROOT)."
	@false
endif

obj/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@

# Header dependencies, so editing a header rebuilds what includes it
-include $(OBJS:.o=.d)

obj/$(NAME).rsrc.o: $(RDEF) $(RSRC_DEPS)
	@mkdir -p obj
	LD_LIBRARY_PATH=$(COSMOE_ROOT)/lib $(COSMOE_ROOT)/bin/rc -o obj/$(NAME).rsrc $(RDEF)
	cd obj && ld -r -b binary $(NAME).rsrc -o $(NAME).rsrc.o
	objcopy --rename-section .data=.cosmoe_rsrc \
		--add-section .note.GNU-stack=/dev/null \
		--set-section-flags .note.GNU-stack=noload,readonly obj/$(NAME).rsrc.o

$(NAME): $(OBJS) $(EXTRA_OBJS) $(RDEF) $(RSRC_DEPS)
	@mkdir -p obj
	$(CXX) $(LDFLAGS) $(OBJS) $(EXTRA_OBJS) -o $@ $(LIBS)
	$(RESOURCES)
	@if command -v mimeset >/dev/null 2>&1; then mimeset -f $@; fi

hpkg:
	sh packaging/build-hpkg.sh

# Host-side tests: only portable code, no Haiku headers.
test: tests/test_core.cpp tests/test_audio.cpp tests/test_skin.cpp \
		tests/test_tags.cpp \
		$(CORE_SRCS) src/core/*.h data/PowerStation.wsz
	@mkdir -p obj
	$(CXX) -std=c++17 -Wall -O1 -g -Isrc/core tests/test_core.cpp \
		src/core/VUMeter.cpp -o obj/test_core
	$(CXX) -std=c++17 -Wall -O1 -g -pthread -Isrc/core tests/test_audio.cpp \
		src/core/PlayHead.cpp src/core/Playlist.cpp src/core/Equalizer.cpp \
		src/core/Icy.cpp -o obj/test_audio
	$(CXX) -std=c++17 -Wall -O1 -g -Isrc/core tests/test_skin.cpp \
		src/core/Archive.cpp src/core/WinampSkin.cpp -lz -o obj/test_skin
	$(CXX) -std=c++17 -Wall -O1 -g -Isrc/core tests/test_tags.cpp \
		src/core/AudioTags.cpp -o obj/test_tags
	./obj/test_core
	./obj/test_audio
	./obj/test_skin
	./obj/test_tags

install: all
	mkdir -p "$(INSTALL_DIR)"
	cp $(NAME) "$(INSTALL_DIR)/"
	@if command -v mimeset >/dev/null 2>&1; then mimeset -f "$(INSTALL_DIR)/$(NAME)"; fi

clean:
	rm -rf obj $(NAME)

.PHONY: all check-platform test install clean hpkg
