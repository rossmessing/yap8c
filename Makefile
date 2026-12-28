# Builds the core the way libretro's build machines expect: make platform=unix|osx|ios-arm64|tvos-arm64|win
CORE_DIR := .
TARGET_NAME := yap8c
ifeq ($(platform),)
  ifeq ($(OS),Windows_NT)
    platform := win
  else ifeq ($(shell uname -s),Darwin)
    platform := osx
  else
    platform := unix
  endif
endif
include Makefile.common

FLAGS := -O3 $(COREFLAGS)
ifeq (,$(findstring win,$(platform)))
  FLAGS += -DLUA_USE_ULONGJMP # quicker, but Windows doesn't have it
endif
ifneq (,$(findstring win,$(platform)))
  TARGET := $(TARGET_NAME)_libretro.dll
  ifeq ($(origin CXX),default) # libretro's servers name a cross compiler in the environment
    CXX := g++
  endif
  ifeq ($(origin CC),default)
    CC := gcc
  endif
  SHARED := -shared -static -static-libgcc -static-libstdc++ -s -Wl,--version-script=src/libretro/link.T
else ifneq (,$(filter ios-arm64 tvos-arm64,$(platform)))
  SDK := $(if $(filter ios%,$(platform)),iphoneos,appletvos)
  TARGET := $(TARGET_NAME)_libretro_$(if $(filter ios%,$(platform)),ios,tvos).dylib
  ifeq ($(IOSSDK),)
    IOSSDK := $(shell xcodebuild -version -sdk $(SDK) Path)
  endif
  CXX = c++ -arch arm64 -isysroot $(IOSSDK) -m$(SDK)-version-min=12.0
  CC = cc -arch arm64 -isysroot $(IOSSDK) -m$(SDK)-version-min=12.0
  FLAGS += -fPIC
  SHARED := -dynamiclib -Wl,-exported_symbol,_retro_*
else ifneq (,$(findstring osx,$(platform)))
  TARGET := $(TARGET_NAME)_libretro.dylib
  FLAGS += -fPIC
  SHARED := -dynamiclib -Wl,-exported_symbol,_retro_*
  ifeq ($(CROSS_COMPILE),1)
    ARCH_FLAGS := -target $(LIBRETRO_APPLE_PLATFORM) -isysroot $(LIBRETRO_APPLE_ISYSROOT)
  endif
else
  TARGET := $(TARGET_NAME)_libretro.so
  FLAGS += -fPIC
  SHARED := -shared -s -Wl,--version-script=src/libretro/link.T -Wl,--no-undefined
  LIBS := -lm
endif

OBJECTS := $(SOURCES_C:.c=.o) $(SOURCES_CXX:.cpp=.o)
ifneq ($(OBJ_DIR),)
  OBJECTS := $(addprefix $(OBJ_DIR)/,$(OBJECTS))
  OBJ_PREFIX := $(OBJ_DIR)/
endif

all: $(TARGET)
$(TARGET): $(OBJECTS)
	$(CXX) $(ARCH_FLAGS) $(SHARED) -o $@ $(OBJECTS) $(LDFLAGS) $(LIBS)
$(OBJ_PREFIX)%.o: %.c
	@mkdir -p $(@D)
	$(CC) $(ARCH_FLAGS) -std=gnu11 -w $(FLAGS) $(CFLAGS) -MMD -MP -c $< -o $@
$(OBJ_PREFIX)%.o: %.cpp
	@mkdir -p $(@D)
	$(CXX) $(ARCH_FLAGS) -std=c++17 $(FLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@
# a changed header rebuilds what uses it
-include $(OBJECTS:.o=.d)
clean:
	rm -f $(OBJECTS) $(OBJECTS:.o=.d) $(TARGET)
.PHONY: all clean
