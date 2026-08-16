# ----------------------------------------------------------------------
# DHG Banking System - Phase 4 Robust Cross-Platform Makefile
# University of Tehran - Advanced Programming
# ----------------------------------------------------------------------

# Compiler and Flags
CXX      = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -O2 -pthread -Iinclude -I.

# Directories
SRC_DIR  = src
OBJ_DIR  = obj
DATA_DIR = data

# OS detection and forcing native commands based on Platform
ifeq ($(OS),Windows_NT)
    EXE             = .exe
    CREATE_DIRS_CMD = if not exist $(OBJ_DIR) mkdir $(OBJ_DIR) && if not exist $(DATA_DIR) mkdir $(DATA_DIR)
    CLEAN_CMD       = rmdir /s /q $(OBJ_DIR) 2>nul & del /f /q user_server$(EXE) admin_server$(EXE) user$(EXE) Admin$(EXE) 2>nul
    RESET_DATA_CMD  = del /f /q $(DATA_DIR)\*.json 2>nul
    # Winsock link flag is absolutely required on Windows to resolve closesocket, setsockopt, socket, etc.
    LIBS            = -lws2_32
    # Windows 10/11 target macro to prevent cpp-httplib version compatibility errors
    CXXFLAGS       += -D_WIN32_WINNT=0x0A00
else
    EXE             = 
    CREATE_DIRS_CMD = mkdir -p $(DATA_DIR) $(OBJ_DIR)
    CLEAN_CMD       = rm -rf $(OBJ_DIR) user_server admin_server user Admin
    RESET_DATA_CMD  = rm -rf $(DATA_DIR)/*.json
    LIBS            = 
endif

# Main Executables
USER_SERVER  = user_server$(EXE)
ADMIN_SERVER = admin_server$(EXE)
USER_CLI     = user$(EXE)
ADMIN_CLI    = Admin$(EXE)

TARGETS      = $(USER_SERVER) $(ADMIN_SERVER) $(USER_CLI) $(ADMIN_CLI)

# Source files (Static wildcard for complete safety on Windows/Unix)
SRCS         = $(wildcard $(SRC_DIR)/models/*.cpp) \
               $(wildcard $(SRC_DIR)/services/*.cpp) \
               $(wildcard $(SRC_DIR)/storage/*.cpp) \
               $(wildcard $(SRC_DIR)/utils/*.cpp)
               
OBJS         = $(patsubst $(SRC_DIR)/%.cpp, $(OBJ_DIR)/%.o, $(SRCS))

# Default Target
all: create_dirs $(TARGETS)

# Create folders safely
create_dirs:
	@$(CREATE_DIRS_CMD)

# Linking user_server with Winsock support
$(USER_SERVER): $(OBJS) user_server.cpp
	@echo Linking $(USER_SERVER)...
	$(CXX) $(CXXFLAGS) user_server.cpp $(OBJS) -o $@ $(LIBS)

# Linking admin_server with Winsock support
$(ADMIN_SERVER): $(OBJS) admin_server.cpp
	@echo Linking $(ADMIN_SERVER)...
	$(CXX) $(CXXFLAGS) admin_server.cpp $(OBJS) -o $@ $(LIBS)

# Linking Phase 3 User CLI
$(USER_CLI): $(OBJS) user.cpp
	@echo Linking $(USER_CLI)...
	$(CXX) $(CXXFLAGS) user.cpp $(OBJS) -o $@ $(LIBS)

# Linking Phase 3 Admin CLI
$(ADMIN_CLI): $(OBJS) Admin.cpp
	@echo Linking $(ADMIN_CLI)...
	$(CXX) $(CXXFLAGS) Admin.cpp $(OBJS) -o $@ $(LIBS)

# Pattern rule for compiling object files
$(OBJ_DIR)/%.o: $(SRC_DIR)/%.cpp
	@echo Compiling $<...
	@if not exist "$(dir $@)" mkdir "$(dir $@)" 2>nul || mkdir -p "$(dir $@)"
	$(CXX) $(CXXFLAGS) -c $< -o $@

# Safe Clean Target
clean:
	@echo Cleaning up build directories...
	@$(CLEAN_CMD)

# Reset local database
reset_data:
	@echo Resetting runtime JSON database...
	@$(RESET_DATA_CMD)

.PHONY: all clean create_dirs reset_data
