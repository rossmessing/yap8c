LOCAL_PATH := $(call my-dir)
CORE_DIR := $(LOCAL_PATH)/..
include $(CORE_DIR)/Makefile.common
include $(CLEAR_VARS)
LOCAL_MODULE := retro
LOCAL_SRC_FILES := $(SOURCES_CXX) $(SOURCES_C)
LOCAL_CFLAGS := -O3 -w -DLUA_USE_ULONGJMP $(COREFLAGS)
LOCAL_CPPFLAGS := -std=c++17 -fexceptions
LOCAL_LDFLAGS := -Wl,--version-script=$(CORE_DIR)/src/libretro/link.T -Wl,-z,max-page-size=16384
include $(BUILD_SHARED_LIBRARY)
