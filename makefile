.PHONY: init build run clean

init:
	cmake -S . -B build

build:
	cmake --build build

run: build
	./build/mini-redis

clean:
	rm -rf build