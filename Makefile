CC ?= cc
CFLAGS = -O2 -g -Wall -Wextra -Iinclude -Isrc
ifeq ($(shell uname -s),Darwin)
SHARED_FLAGS = -dynamiclib
else
SHARED_FLAGS = -shared
endif
.PHONY: test arm clean
test:
	@mkdir -p build
	$(CC) $(CFLAGS) -fPIC $(SHARED_FLAGS) src/chordgen.c -o build/chordgen-host.so
	$(CC) $(CFLAGS) test/smoke.c -o build/smoke -ldl
	./build/smoke build/chordgen-host.so
	python3 -c "import json;json.load(open('module.json'))" && echo "module.json ok"
arm:
	./scripts/build.sh
clean:
	rm -rf build
