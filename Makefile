# Shortcuts for the console; CMake does the work.
#   make run                                   build what has changed, and play
#   make run ARGS="--host --ship royal-clipper"  with options (--help lists them)

.PHONY: run build

run: build
	./build/release/bin/fairwinds $(ARGS)

build: build/release/build.ninja
	cmake --build --preset release

build/release/build.ninja:
	cmake --preset release
