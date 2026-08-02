CXX      = g++
CXXFLAGS = -std=c++17 -Wall -I include

# account.cpp now contains both Account and AccountRequest
SHARED_SRC = \
	src/models/account.cpp \
	src/models/branch.cpp \
	src/models/Feesettings.cpp \
	src/models/Transaction.cpp \
	src/models/user.cpp \
	src/storage/storage.cpp \
	src/utils/Hash.cpp \
	src/utils/Idgenerator.cpp

ADMIN_SRC = \
	admin.cpp \
	src/services/Adminservice.cpp \
	src/services/Bankservice.cpp \
	$(SHARED_SRC)

USER_SRC = \
	user.cpp \
	src/services/userservice.cpp \
	$(SHARED_SRC)

.PHONY: all admin user clean

all: admin user

admin: $(ADMIN_SRC)
	$(CXX) $(CXXFLAGS) $(ADMIN_SRC) -o admin.exe
	@echo "==> admin.exe built"

user: $(USER_SRC)
	$(CXX) $(CXXFLAGS) $(USER_SRC) -o user.exe
	@echo "==> user.exe built"

clean:
	del /Q admin.exe user.exe 2>nul || true