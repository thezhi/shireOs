# Build and run the ShireNode core tests on a PC (no ESP32 needed).
#   make -C firmware/shirenode/test_host
CXX ?= g++
CXXFLAGS ?= -std=c++17 -O1 -g -Wall -Wextra -Werror -Wno-unused-function
CORE := ../lib/shirecore/src
SRCS := $(wildcard $(CORE)/*.cpp) $(wildcard test_*.cpp) main.cpp
BIN := shirecore_tests

.PHONY: test clean replay
test: $(BIN)
	./$(BIN)

$(BIN): $(SRCS) $(wildcard $(CORE)/*.h) shiretest.h
	$(CXX) $(CXXFLAGS) -I$(CORE) -I. $(SRCS) -lm -o $@

replay: shire_replay

shire_replay: replay.cpp $(wildcard $(CORE)/*.cpp) $(wildcard $(CORE)/*.h)
	$(CXX) $(CXXFLAGS) -I$(CORE) replay.cpp $(wildcard $(CORE)/*.cpp) -lm -o $@

clean:
	rm -f $(BIN) shire_replay
