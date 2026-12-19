CXX := g++
CXXFLAGS := -std=c++17 -Wall -Wextra -Iinclude

ifeq ($(OS),Windows_NT)
LDFLAGS := -lws2_32
else
LDFLAGS :=
endif

CORE_SRCS := src/Models.cpp src/Repositories.cpp src/ExternalServices.cpp src/Services.cpp src/View.cpp src/Controller.cpp src/WebServer.cpp src/WebController.cpp
APP_BIN := cpms
TEST_BIN := test_cpms

.PHONY: all run run-cli test clean

all: $(APP_BIN) $(TEST_BIN)

$(APP_BIN): $(CORE_SRCS) src/main.cpp
	$(CXX) $(CXXFLAGS) $(CORE_SRCS) src/main.cpp -o $(APP_BIN) $(LDFLAGS)

$(TEST_BIN): $(CORE_SRCS) tests/test_cpms.cpp
	$(CXX) $(CXXFLAGS) $(CORE_SRCS) tests/test_cpms.cpp -o $(TEST_BIN) $(LDFLAGS)

run: $(APP_BIN)
	./$(APP_BIN)

run-cli: $(APP_BIN)
	./$(APP_BIN) --cli

test: $(TEST_BIN)
	./$(TEST_BIN)

clean:
	rm -f $(APP_BIN) $(TEST_BIN) $(APP_BIN).exe $(TEST_BIN).exe
	rm -rf data test_data_*
