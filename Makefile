CXX ?= c++
CC ?= cc
CXXFLAGS ?= -O3 -Wall -Wextra -Wpedantic -std=c++20
CFLAGS ?= -O3 -Wall -Wextra -std=c11
.PHONY: all test clean
all: build/autocorrect-cli model/candidate-scores.bin
build/model.o: third_party/makes-sense/model.c third_party/makes-sense/model.h
	mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@
build/autocorrect-cli: build/model.o src/engine.cpp src/engine.hpp src/cli.cpp
	$(CXX) $(CXXFLAGS) -Ithird_party/makes-sense -Isrc src/engine.cpp src/cli.cpp build/model.o -lm -lcrypto -pthread -o $@
model/candidate-scores.bin: build/autocorrect-cli model/student.bin model/words.txt model/known-english.txt
	(cd model && sha256sum -c SHA256SUMS)
	build/autocorrect-cli model --build-cache $@.tmp
	mv $@.tmp $@
test: all
	python3 tests/evaluate.py
clean:
	rm -rf build model/candidate-scores.bin
