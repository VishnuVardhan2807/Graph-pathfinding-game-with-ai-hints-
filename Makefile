CXX := g++
CXXFLAGS := -std=c++17 -Wall -O2 -Iinclude
LDFLAGS := -lcurl

SRC := src/Grid.cpp src/AStar.cpp src/GeminiClient.cpp src/main.cpp
OBJ := $(SRC:.cpp=.o)
TARGET := pathgame

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LDFLAGS)

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f $(OBJ) $(TARGET) run_log.txt

run: all
	./$(TARGET)

.PHONY: all clean run
