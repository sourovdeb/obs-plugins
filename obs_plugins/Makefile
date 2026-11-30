CXX ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Wno-unused-function -Icore/include -Icore/src
LDFLAGS ?= -pthread -lm
SRC = core/src/vm_api.cpp
HEADERS = $(wildcard core/src/*.hpp core/include/*.h)

.PHONY: all test asan host clean cli

all: build/voice-match build/vm_tests build/vm_host

build:
	mkdir -p build

build/voice-match: cli/main.cpp $(SRC) $(HEADERS) | build
	$(CXX) $(CXXFLAGS) -o $@ cli/main.cpp $(SRC) $(LDFLAGS)

build/vm_tests: tests/test_main.cpp $(SRC) $(HEADERS) | build
	$(CXX) $(CXXFLAGS) -o $@ tests/test_main.cpp $(SRC) $(LDFLAGS)

cli: build/voice-match

build/cleanup_tests: tests/test_voice_cleanup.cpp $(HEADERS) | build
	$(CXX) $(CXXFLAGS) -o $@ tests/test_voice_cleanup.cpp

test: build/vm_tests build/cleanup_tests
	./build/cleanup_tests
	cd $(CURDIR) && ./build/vm_tests

HOST_INC = -Itests/hoststub -Iplugin/src -Icore/include -Icore/src
HOST_SRC = plugin/src/plugin-main.cpp plugin/src/voice_match_filter.cpp \
	plugin/src/voice_isolation_filter.cpp core/src/vm_api.cpp \
	tests/hoststub/obs_stub.cpp tests/hoststub/plugin_support_stub.cpp \
	tests/host_driver.cpp

build/vm_host: $(HOST_SRC) $(HEADERS) | build
	$(CXX) $(CXXFLAGS) $(HOST_INC) -o $@ $(HOST_SRC) $(LDFLAGS)

host: build/vm_host
	cd $(CURDIR) && ./build/vm_host

asan: tests/test_main.cpp $(SRC)
	mkdir -p build
	$(CXX) -std=c++17 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer \
		-Icore/include -Icore/src -o build/vm_tests_asan tests/test_main.cpp $(SRC) -pthread -lm
	cd $(CURDIR) && ./build/vm_tests_asan

clean:
	rm -rf build
