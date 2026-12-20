CXX = g++
CXXFLAGS = -std=c++17 -Wall -Iinclude -pthread

COMMON_SRC = src/protocol.cpp \
             src/document.cpp \
             src/jsonparser.cpp

SERVER_SRC = src/server_main.cpp \
             src/server.cpp \
             src/requesthandler.cpp \
             src/schema.cpp \
             src/storage.cpp \
             src/list.cpp \
             src/daemon.cpp \
             $(COMMON_SRC)

CLIENT_SRC = src/client_main.cpp \
             src/client.cpp \
             src/clientparser.cpp \
             src/clientconfig.cpp \
             $(COMMON_SRC)

SERVER_OBJ = $(SERVER_SRC:.cpp=.o)
CLIENT_OBJ = $(CLIENT_SRC:.cpp=.o)

.PHONY: all clean

all: db_server db_client

db_server: $(SERVER_OBJ)
	$(CXX) $(CXXFLAGS) $^ -o $@

db_client: $(CLIENT_OBJ)
	$(CXX) $(CXXFLAGS) $^ -o $@

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@

-include $(SERVER_OBJ:.o=.d)
-include $(CLIENT_OBJ:.o=.d)

clean:
	rm -f src/*.o src/*.d db_server db_client