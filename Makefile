CXX      = g++
CXXFLAGS = -std=c++17 -Wall -I include

# ── shared source files (used by both targets) ─────────────────
SHARED_SRC = \
	src/models/account.cpp \
	src/models/branch.cpp \
	src/models/Feesettings.cpp \
	src/models/Transaction.cpp \
	src/models/user.cpp \
	src/storage/storage.cpp \
	src/utils/Hash.cpp \
	src/utils/Idgenerator.cpp

# ── admin ──────────────────────────────────────────────────────
ADMIN_SRC = \
	admin.cpp \
	src/services/Adminservice.cpp \
	src/services/Bankservice.cpp \
	$(SHARED_SRC)

# ── user ───────────────────────────────────────────────────────
USER_SRC = \
	user.cpp \
	src/services/userservice.cpp \
	$(SHARED_SRC)

# ── targets ────────────────────────────────────────────────────
.PHONY: all admin user clean

all: admin user

admin: $(ADMIN_SRC)
	$(CXX) $(CXXFLAGS) $(ADMIN_SRC) -o admin.exe
	@echo "==> admin.exe built successfully"

user: $(USER_SRC)
	$(CXX) $(CXXFLAGS) $(USER_SRC) -o user.exe
	@echo "==> user.exe built successfully"

clean:
	del /Q admin.exe user.exe 2>nul || true
	@echo "==> cleaned"