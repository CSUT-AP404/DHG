CXX      = g++
CXXFLAGS = -std=c++17 -Wall -Iinclude

TARGET = bank_system
SRCS   = main.cpp $(shell find src -name '*.cpp')
OBJS   = $(SRCS:.cpp=.o)

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $(CXXFLAGS) -o $(TARGET) $(OBJS)

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(TARGET)

run: $(TARGET)
	./$(TARGET)
