# slwm - a small X11 window manager.
#
# Common targets:
#   make                 build ./slwm
#   make clean           remove build artifacts
#   make install         install to $(PREFIX)/bin (default /usr/local/bin)
#   make uninstall       remove the installed binary
#
# Override settings from the command line, for example:
#   make PREFIX=/usr
#   make CXX=clang++

CXX        ?= g++
PKG_CONFIG ?= pkg-config
PREFIX     ?= /usr/local
BINDIR     ?= $(PREFIX)/bin

TARGET := slwm
SRC    := slwm.cpp
OBJ    := $(SRC:.cpp=.o)
DEP    := $(OBJ:.o=.d)

CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -fno-exceptions -fno-rtti
CPPFLAGS ?=
LDFLAGS  ?=
LDLIBS   ?=

# Use pkg-config when it is available; otherwise fall back to the standard
# X11/Xft/fontconfig libraries and include paths.
PKG_CFLAGS := $(shell $(PKG_CONFIG) --cflags x11 xft fontconfig 2>/dev/null)
PKG_LIBS   := $(shell $(PKG_CONFIG) --libs x11 xft fontconfig 2>/dev/null)

ifeq ($(strip $(PKG_LIBS)),)
  CPPFLAGS += -I/usr/include/freetype2
  LDLIBS   += -lX11 -lXft -lfontconfig
else
  CPPFLAGS += $(PKG_CFLAGS)
  LDLIBS   += $(PKG_LIBS)
endif

# Generate header dependency files automatically.
CPPFLAGS += -MMD -MP

.PHONY: all clean install uninstall
.DELETE_ON_ERROR:

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(OBJ) $(LDLIBS) -o $@

%.o: %.cpp
	$(CXX) $(CXXFLAGS) $(CPPFLAGS) -c $< -o $@

-include $(DEP)

install: $(TARGET)
	install -Dm755 $(TARGET) $(DESTDIR)$(BINDIR)/$(TARGET)

uninstall:
	rm -f $(DESTDIR)$(BINDIR)/$(TARGET)

clean:
	rm -f $(OBJ) $(DEP) $(TARGET)
