CXX      := g++
CXXFLAGS := -std=c++17 -Wall -Wextra -O2 -Iinclude
LDFLAGS  :=

SHARED_OBJS := \
    src/models/user.o          \
    src/models/account.o       \
    src/models/branch.o        \
    src/models/Transaction.o   \
    src/models/Feesettings.o   \
    src/storage/storage.o      \
    src/utils/Hash.o           \
    src/utils/Idgenerator.o

ADMIN_OBJS := $(SHARED_OBJS)        \
    src/services/Bankservice.o      \
    src/services/Adminservice.o     \
    src/cli/CLI.o                   \
    src/cli/AdminCLI.o              \
    src/cli/CLIHelpers.o            \
    admin.o

USER_OBJS := $(SHARED_OBJS)         \
    src/services/userservice.o      \
    src/cli/UserCLI.o               \
    src/cli/CLIHelpers.o            \
    user.o

.PHONY: all clean asan

all: admin user

admin: $(ADMIN_OBJS)
	$(CXX) $(CXXFLAGS) $^ -o $@ $(LDFLAGS)

user: $(USER_OBJS)
	$(CXX) $(CXXFLAGS) $^ -o $@ $(LDFLAGS)

%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

asan: CXXFLAGS += -fsanitize=address -g
asan: LDFLAGS  += -fsanitize=address
asan: all

clean:
	find . -name "*.o" -delete
	rm -f admin user