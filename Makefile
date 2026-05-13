CXX = g++
CXXFLAGS = -Wall -Wextra -O3 -std=c++98 -D_REENTRANT -I./src
LDFLAGS = -lpthread -lssl -lcrypto

SRCS = src/main.cpp \
       src/Server.cpp \
       src/Worker.cpp \
       src/ProxySession.cpp \
       src/TlsContext.cpp \
       src/ConfigManager.cpp \
       src/Logger.cpp

OBJS = $(SRCS:.cpp=.o)

TARGET = tps_proxy

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LDFLAGS)

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(TARGET)

.PHONY: all clean
