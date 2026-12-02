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
	@mkdir -p build/movy build/schwung
	python3 scripts/gen-module-json.py --target movy -o build/movy/module.json
	python3 scripts/gen-module-json.py --target schwung -o build/schwung/module.json
	diff build/movy/module.json module.json
	! grep -q pad_layout build/schwung/module.json
	cp build/chordgen-host.so build/movy/dsp.so; cp build/chordgen-host.so build/schwung/dsp.so
	@echo "packages ok (movy, schwung)"
arm:
	./scripts/build.sh
clean:
	rm -rf build
