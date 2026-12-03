CXX      := g++
CXXFLAGS := -std=c++17 -Os -s -fno-exceptions -fno-rtti -Wall -Wextra -MMD -MP
CPPFLAGS := $(shell pkg-config --cflags x11 xft fontconfig 2>/dev/null || echo -I/usr/include/freetype2)
LDLIBS   := $(shell pkg-config --libs x11 xft fontconfig 2>/dev/null || echo -lX11 -lXft)

TARGET   := slwm
SRC      := slwm.cpp
OBJ      := $(SRC:.cpp=.o)
DEP      := $(SRC:.cpp=.d)

PREFIX   ?= /usr/local
BINDIR   := $(PREFIX)/bin

.PHONY: all clean install uninstall

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CXX) $(CXXFLAGS) $(OBJ) $(LDLIBS) -o $@

%.o: %.cpp
	$(CXX) $(CXXFLAGS) $(CPPFLAGS) -c $< -o $@

-include $(DEP)

install: $(TARGET)
	install -Dm755 $(TARGET) $(BINDIR)/$(TARGET)

uninstall:
	rm -f $(BINDIR)/$(TARGET)

clean:
	rm -f $(OBJ) $(DEP) $(TARGET)
