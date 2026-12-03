CXX      := g++
FT_INC   := $(shell pkg-config --cflags freetype2 2>/dev/null || echo -I/usr/include/freetype2)
XFT_INC  := $(shell pkg-config --cflags xft 2>/dev/null)
CXXFLAGS := -std=c++17 -Os -s -fno-exceptions -fno-rtti -Wall -Wextra -MMD -MP $(XFT_INC) $(FT_INC)
LDLIBS   := -lX11 $(shell pkg-config --libs xft 2>/dev/null || echo -lXft)
TARGET   := slwm
PREFIX   := /usr/local
BINDIR   := $(PREFIX)/bin

DEPS := $(TARGET).d

.PHONY: all install uninstall clean

all: install

$(TARGET): slwm.cpp slwm.hpp
	$(CXX) $(CXXFLAGS) slwm.cpp $(LDLIBS) -o $(TARGET)

install: $(TARGET)
	install -d $(DESTDIR)$(BINDIR)
	install -m755 $(TARGET) $(DESTDIR)$(BINDIR)/$(TARGET)

uninstall:
	rm -f $(DESTDIR)$(BINDIR)/$(TARGET)

clean:
	rm -f $(TARGET) $(DEPS)

-include $(DEPS)
