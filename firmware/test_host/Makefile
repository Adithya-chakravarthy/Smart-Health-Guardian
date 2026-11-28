SRC_DIR = ../smart_health_guardian
CXXFLAGS = -std=c++17 -O1 -Wall -Wextra

test_logic: test_logic.cpp $(SRC_DIR)/fall_detector.cpp $(SRC_DIR)/health_alerts.cpp $(SRC_DIR)/ecg_buffer.h
	$(CXX) $(CXXFLAGS) -o $@ test_logic.cpp $(SRC_DIR)/fall_detector.cpp $(SRC_DIR)/health_alerts.cpp -lm

run: test_logic
	./test_logic

clean:
	rm -f test_logic

.PHONY: run clean
.DEFAULT_GOAL := run
