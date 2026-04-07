CXX      = g++
CXXFLAGS = -std=c++17 -Wall -O2 $(shell pkg-config --cflags gtk4)
LIBS     = $(shell pkg-config --libs gtk4)
TARGET   = screenshot_tool
SRCS     = main.cpp
OBJS     = $(SRCS:.cpp=.o)

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $(OBJS) -o $@ $(LIBS)

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(TARGET)

run: $(TARGET)
	GTK_A11Y=none ./$(TARGET)

.PHONY: all clean run
