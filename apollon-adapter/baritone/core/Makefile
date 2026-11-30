CXX ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Wpedantic -Iinclude

BINARIES := pathfinder_test block_and_task_test

all: $(BINARIES)

pathfinder_test: tests/pathfinder_test.cpp src/pathfinder.cpp
	$(CXX) $(CXXFLAGS) $^ -o $@

block_and_task_test: tests/block_and_task_test.cpp src/pathfinder.cpp src/blockregistry.cpp src/blockinfer.cpp src/toolinfo.cpp src/storage.cpp src/value.cpp src/task.cpp src/woodcutter.cpp src/cache.cpp src/raycast.cpp src/command.cpp src/controller.cpp
	$(CXX) $(CXXFLAGS) $^ -o $@

classify: tools/classify_blocks.cpp src/blockinfer.cpp
	$(CXX) $(CXXFLAGS) $^ -o $@

pack:
	python3 tools/build_pack.py

test: $(BINARIES)
	./pathfinder_test
	./block_and_task_test

clean:
	rm -f $(BINARIES) classify baritone-demo.mcpack

.PHONY: all test clean pack
