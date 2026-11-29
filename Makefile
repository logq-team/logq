GO ?= go
ifeq ($(origin CXX), default)
CXX = g++-14
endif
CXX ?= g++-14
GDB ?= gdb
PKG_CONFIG ?= pkg-config
OVERVIEW_FILE ?= res/cpp/test.log
OVERVIEW_BEGIN ?= 0
OVERVIEW_END ?= 20
BENCH_FILES ?= $(OVERVIEW_FILE)
BENCH_WORKERS ?= 1,2,4,8
BENCH_ANALYZER ?= tokens
MATCHER_SOURCE = src/cppengine/literal_matcher.cpp src/cppengine/literal_matcher_avx2.cpp
MATCHER_HEADER = src/cppengine/literal_matcher.h
CXX_DEBUG_FLAGS = -O0 -g3 -fno-omit-frame-pointer

.PHONY: all build debug test hooks overview-demo cpp-test overview-api-demo
.PHONY: debug-demo overview-demo-debug overview-api-demo-debug
.PHONY: overview-bench overview-bench-debug
.PHONY: overview-range-demo overview-range-demo-debug

all: build

build:
	mkdir -p build
	CGO_ENABLED=1 CXX="$(CXX)" $(GO) build -o build/logq ./src/cli

debug:
	mkdir -p build
	CGO_ENABLED=1 CXX="$(CXX)" CGO_CFLAGS="-O0 -g3" CGO_CXXFLAGS="-O0 -g3 -fno-omit-frame-pointer" \
		$(GO) build -gcflags='all=-N -l' -ldflags=-compressdwarf=false -o build/logq-debug ./src/cli

debug-demo: debug
	$(GDB) -q -x scripts/debug-demo.gdb

test: cpp-test
	CGO_ENABLED=1 CXX="$(CXX)" $(GO) test ./...

cpp-test: build/overview-test
	./build/overview-test

build/overview-test: tests/cpp/literal_matcher_test.cpp tests/cpp/overview_test.cpp src/cppengine/overview.cpp $(MATCHER_SOURCE) src/cppengine/overview.h $(MATCHER_HEADER) src/cppengine/lq_overview.cpp src/cppengine/lq_overview.h src/cppengine/lq_overview_internal.h Makefile
	@$(PKG_CONFIG) --exists gtest_main || { echo "[CPP][ERROR] Install libgtest-dev and pkg-config to run C++ tests" >&2; exit 1; }
	mkdir -p build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++23 -fopenmp -Wall -Wextra -Wpedantic -I src/cppengine \
		$(shell $(PKG_CONFIG) --cflags gtest_main) tests/cpp/literal_matcher_test.cpp tests/cpp/overview_test.cpp src/cppengine/overview.cpp $(MATCHER_SOURCE) src/cppengine/lq_overview.cpp \
		-o $@ $(shell $(PKG_CONFIG) --libs gtest_main)

overview-demo: build/overview-demo
	./build/overview-demo "$(OVERVIEW_FILE)"

overview-range-demo: build/overview-demo
	./build/overview-demo "$(OVERVIEW_FILE)" "$(OVERVIEW_BEGIN)" "$(OVERVIEW_END)"

build/overview-demo: examples/overview/main.cpp src/cppengine/overview.cpp $(MATCHER_SOURCE) src/cppengine/overview.h $(MATCHER_HEADER) Makefile src/cppengine/log.h
	mkdir -p build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++23 -Wall -Wextra -Wpedantic -I src/cppengine \
		examples/overview/main.cpp src/cppengine/overview.cpp $(MATCHER_SOURCE) -o $@

overview-demo-debug: build/overview-demo-debug
	$(GDB) -q -ex 'break main' -ex 'break analyze_file' -ex run \
		--args ./build/overview-demo-debug "$(OVERVIEW_FILE)"

overview-range-demo-debug: build/overview-demo-debug
	$(GDB) -q -ex 'break main' -ex 'break analyze_file_range' -ex run \
		--args ./build/overview-demo-debug "$(OVERVIEW_FILE)" "$(OVERVIEW_BEGIN)" "$(OVERVIEW_END)"

build/overview-demo-debug: examples/overview/main.cpp src/cppengine/overview.cpp $(MATCHER_SOURCE) src/cppengine/overview.h $(MATCHER_HEADER) Makefile src/cppengine/log.h
	mkdir -p build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(CXX_DEBUG_FLAGS) -std=c++23 -Wall -Wextra -Wpedantic -I src/cppengine \
		examples/overview/main.cpp src/cppengine/overview.cpp $(MATCHER_SOURCE) -o $@

overview-api-demo: build/overview-api-demo
	./build/overview-api-demo

build/overview-api-demo: examples/overview_api/main.cpp src/cppengine/lq_overview.cpp src/cppengine/lq_overview.h src/cppengine/lq_overview_internal.h src/cppengine/overview.cpp $(MATCHER_SOURCE) src/cppengine/overview.h $(MATCHER_HEADER) Makefile src/cppengine/log.h
	mkdir -p build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++23 -fopenmp -Wall -Wextra -Wpedantic -I src/cppengine \
		examples/overview_api/main.cpp src/cppengine/lq_overview.cpp src/cppengine/overview.cpp $(MATCHER_SOURCE) -o $@

overview-api-demo-debug: build/overview-api-demo-debug
	$(GDB) -q -ex 'break main' -ex 'break lq_overview' -ex run \
		--args ./build/overview-api-demo-debug

build/overview-api-demo-debug: examples/overview_api/main.cpp src/cppengine/lq_overview.cpp src/cppengine/lq_overview.h src/cppengine/lq_overview_internal.h src/cppengine/overview.cpp $(MATCHER_SOURCE) src/cppengine/overview.h $(MATCHER_HEADER) Makefile src/cppengine/log.h
	mkdir -p build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(CXX_DEBUG_FLAGS) -std=c++23 -fopenmp -Wall -Wextra -Wpedantic -I src/cppengine \
		examples/overview_api/main.cpp src/cppengine/lq_overview.cpp src/cppengine/overview.cpp $(MATCHER_SOURCE) -o $@

overview-bench: build/overview-benchmark
	./build/overview-benchmark --analyzer "$(BENCH_ANALYZER)" "$(BENCH_WORKERS)" $(BENCH_FILES)

build/overview-benchmark: examples/overview_benchmark/main.cpp src/cppengine/lq_overview.cpp src/cppengine/lq_overview.h src/cppengine/lq_overview_internal.h src/cppengine/overview.cpp $(MATCHER_SOURCE) src/cppengine/overview.h $(MATCHER_HEADER) Makefile src/cppengine/log.h
	mkdir -p build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -O2 -std=c++23 -fopenmp -Wall -Wextra -Wpedantic -I src/cppengine \
		examples/overview_benchmark/main.cpp src/cppengine/lq_overview.cpp src/cppengine/overview.cpp $(MATCHER_SOURCE) -o $@

overview-bench-debug: build/overview-benchmark-debug
	$(GDB) -q -ex 'break main' -ex 'break analyze_line_candidates' -ex 'break logq::literal_matcher::find_matches' -ex 'break logq::literal_matcher::find_matches_avx2' -ex run \
		--args ./build/overview-benchmark-debug --analyzer "$(BENCH_ANALYZER)" "$(BENCH_WORKERS)" $(BENCH_FILES)

build/overview-benchmark-debug: examples/overview_benchmark/main.cpp src/cppengine/lq_overview.cpp src/cppengine/lq_overview.h src/cppengine/lq_overview_internal.h src/cppengine/overview.cpp $(MATCHER_SOURCE) src/cppengine/overview.h $(MATCHER_HEADER) Makefile src/cppengine/log.h
	mkdir -p build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(CXX_DEBUG_FLAGS) -std=c++23 -fopenmp -Wall -Wextra -Wpedantic -I src/cppengine \
		examples/overview_benchmark/main.cpp src/cppengine/lq_overview.cpp src/cppengine/overview.cpp $(MATCHER_SOURCE) -o $@

hooks:
	git config core.hooksPath .githooks
