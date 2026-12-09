CXX      ?= g++
.DEFAULT_GOAL := all
PREFIX   ?= /usr
DESTDIR  ?=
CXXFLAGS := -Wall -Wextra -std=c++17 -O2 -MMD -MP
ASSET_CPPFLAGS = -DMAYOBROS_ASSET_DIR=\"$(PREFIX)/share/mayobros/assets\"
LIBS     := -Lvendor/lib -lbox2d -lraylib -lGL -lm -lpthread -lrt -lX11

# Por el Box2D
INCLUDES := $(shell find src -type d -exec echo -I{} \;) -Ivendor/include

SRCS := $(shell find src -type f -name '*.cpp')
OBJS := $(patsubst src/%.cpp, build/%.o, $(SRCS))

DEPS := $(OBJS:.o=.d)

-include $(DEPS)

TARGET := mayobros

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $^ -o $@ $(LIBS)

build/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(ASSET_CPPFLAGS) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

clean:
	rm -rf build $(TARGET)

.PHONY: install
install: $(TARGET)
	install -d $(DESTDIR)$(PREFIX)/bin
	install -m 755 $(TARGET) $(DESTDIR)$(PREFIX)/bin/mayobros
	install -d $(DESTDIR)$(PREFIX)/share/mayobros
	cp -r src/assets $(DESTDIR)$(PREFIX)/share/mayobros/
