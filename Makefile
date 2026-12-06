CXX := g++
CXXFLAGS := -std=c++14 -O3 -Wall -Wextra -Werror -pedantic -Isrc

SRC_ENGINE := src/engine.cpp
SRC_MAIN := src/main.cpp
SRC_TEST := tests/test_invariants.cpp

TARGET_BIN := bond_engine
TEST_BIN := test_invariants

.PHONY: all build test run clean

all: build test

build: $(TARGET_BIN) $(TEST_BIN)

$(TARGET_BIN): $(SRC_ENGINE) $(SRC_MAIN) src/date.hpp src/day_count.hpp src/schedule.hpp src/bond_engine.hpp
	$(CXX) $(CXXFLAGS) $(SRC_ENGINE) $(SRC_MAIN) -o $(TARGET_BIN)

$(TEST_BIN): $(SRC_ENGINE) $(SRC_TEST) src/date.hpp src/day_count.hpp src/schedule.hpp src/bond_engine.hpp
	$(CXX) $(CXXFLAGS) $(SRC_ENGINE) $(SRC_TEST) -o $(TEST_BIN)

test: $(TEST_BIN)
	./$(TEST_BIN)

run: $(TARGET_BIN) $(TEST_BIN)
	./$(TEST_BIN)
	./$(TARGET_BIN) data/sample_bonds.csv

clean:
	rm -f $(TARGET_BIN) $(TEST_BIN) $(TARGET_BIN).exe $(TEST_BIN).exe
