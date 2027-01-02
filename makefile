.PHONY: init build run clean format format-check lint

SOURCES := $(shell find src include -name '*.cpp' -o -name '*.hpp')

init:
	cmake -S . -B build

build:
	cmake --build build

run: build
	./build/mini-redis

clean:
	rm -rf build

format:
	clang-format -i $(SOURCES)

format-check:
	clang-format --dry-run --Werror $(SOURCES)

lint: build
	clang-tidy -p build $(wildcard src/*.cpp)