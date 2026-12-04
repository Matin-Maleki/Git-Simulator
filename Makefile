CXX ?= g++
CXXFLAGS ?= -std=c++11 -Wall -Wextra -pedantic -O2
CPPFLAGS ?= -Iinclude

SOURCES = src/main.cpp src/FileSystem.cpp src/Repository.cpp src/Workspace.cpp src/CommandProcessor.cpp
TARGET = phase2-git-simulator

.PHONY: all clean test

all: $(TARGET)

$(TARGET): $(SOURCES) include/FileSystem.h include/Repository.h include/Workspace.h include/CommandProcessor.h
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(SOURCES) -o $(TARGET)

clean:
	rm -f $(TARGET) phase1-git-simulator phase1-git-simulator.exe phase2-git-simulator.exe

test: all
	bash tests/phase2_smoke_test.sh
