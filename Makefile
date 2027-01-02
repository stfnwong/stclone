# Makefile for ShaderToy clone 
#

# Plain "make" builds everything. Without this the first rule in the file (an
# object file) would be the default.
.DEFAULT_GOAL := all

# OUTPUT DIRS
BIN_DIR=bin
OBJ_DIR=obj
SRC_DIR=src
TEST_DIR=test
TEST_BIN_DIR=$(BIN_DIR)
PROGRAM_DIR=program

# SDL2 and GLEW flags come from pkg-config, which knows where they are installed:
# /usr on Linux, /opt/homebrew (Apple Silicon) or /usr/local (Intel) with Homebrew
PKGS=sdl2 glew
ifneq ($(shell pkg-config --exists $(PKGS) && echo yes), yes)
    $(error pkg-config can't find $(PKGS). Install pkg-config and the SDL2 and GLEW development packages (on macOS: brew install pkg-config sdl2 glew))
endif
PKG_CFLAGS=$(shell pkg-config --cflags $(PKGS))
PKG_LIBS=$(shell pkg-config --libs $(PKGS))

# Platform specific GL. Apple marks OpenGL deprecated and warns on every call
# without GL_SILENCE_DEPRECATION. It still works, up to OpenGL 4.1.
ifeq ($(shell uname -s), Darwin)
	GLLIBS=$(PKG_LIBS) -framework OpenGL
	PLATFORM_FLAGS=-DGL_SILENCE_DEPRECATION
else
	GLLIBS=$(PKG_LIBS) -lGL
	PLATFORM_FLAGS=
endif

# Tool options
CXX=g++
OPT=-O0
CXXFLAGS=-Wall -pedantic -g2 -std=c++20 -D_REENTRANT $(OPT) -I$(SRC_DIR) $(PKG_CFLAGS) $(PLATFORM_FLAGS)
# Write header dependencies for each object to obj/*.d
DEPFLAGS=-MMD -MP
CXXFLAGS+=$(DEPFLAGS)
TESTFLAGS=
LDFLAGS=-pthread
LIBS = $(GLLIBS)
TEST_LIBS=
INCS=-I$(SRC_DIR)


.PHONY: clean all test program

SOURCES = $(wildcard $(SRC_DIR)/*.cpp)
INCLUDES = $(wildcard $(SRC_DIR)/*.hpp)

# Objects 
$(OBJ_DIR)/%.o: $(SRC_DIR)/%.cpp 
	$(CXX) -c $< -o $@ $(CXXFLAGS)

OBJECTS := $(SOURCES:$(SRC_DIR)/%.cpp=$(OBJ_DIR)/%.o)
$(OBJECTS): $(OBJ_DIR)/%.o : $(SRC_DIR)/%.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

# Unit tests 
TEST_SOURCES = $(wildcard $(TEST_DIR)/*.cpp)
TEST_OBJECTS  := $(TEST_SOURCES:$(TEST_DIR)/%.cpp=$(OBJ_DIR)/%.o)

$(TEST_OBJECTS): $(OBJ_DIR)/%.o : $(TEST_DIR)/%.cpp 
	$(CXX) $(CXXFLAGS)  -c $< -o $@ 

# ==== TEST TARGETS ==== #
TESTS=test_shader
TEST_BINS=$(addprefix $(TEST_BIN_DIR)/,$(TESTS))

# The real target is the file in bin/, so make can tell when it is up to date
$(TEST_BINS): $(TEST_BIN_DIR)/%: $(OBJ_DIR)/%.o $(OBJECTS)
	$(CXX) $(LDFLAGS) $(OBJECTS) $<\
		-o $@ $(LIBS) $(TEST_LIBS)

# So that "make test_shader" still works
.PHONY: $(TESTS)
$(TESTS): %: $(TEST_BIN_DIR)/%


# ==== PROGRAM TARGETS ==== #
PROGRAMS=stclone
PROGRAM_SOURCES = $(wildcard $(PROGRAM_DIR)/*.cpp)
PROGRAM_OBJECTS = $(PROGRAM_SOURCES:$(PROGRAM_DIR)/%.cpp=$(OBJ_DIR)/%.o)

$(PROGRAM_OBJECTS) : $(OBJ_DIR)/%.o : $(PROGRAM_DIR)/%.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(PROGRAMS): $(OBJECTS) $(PROGRAM_OBJECTS) 
	$(CXX) $(LDFLAGS) $(OBJECTS) $(OBJ_DIR)/$@.o\
		-o $@ $(LIBS) $(TEST_LIBS)

# Main targets 
all : program test

test: $(TEST_BINS)

program: $(PROGRAMS)

#program: $(OBJECTS) main.o
#	$(CXX) $(LDFLAGS) $(OBJECTS) -o $(BIN_DIR)/$@ $(LIBS) $(TEST_LIBS)

clean:
	rm -rfv *.o $(OBJ_DIR)/*.o $(OBJ_DIR)/*.d
	rm -fv $(TEST_BINS)
	rm -fv $(PROGRAMS)

print-%:
	@echo $* = $($*)

# Header dependencies - added here so editing a .hpp rebuilds every object 
# that includes it.
# Kept at the end so the rules in the .d files don't change the default goal.
-include $(OBJECTS:.o=.d) $(TEST_OBJECTS:.o=.d) $(PROGRAM_OBJECTS:.o=.d)
