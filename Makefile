# ==============================================================================
#                  AP Project - Phase 4 Makefile (DHG) - Version 3
# ==============================================================================

CXX      = g++
CXXFLAGS = -std=c++17 -O2 -Wall -Wextra -I. -Iinclude

# تشخیص سیستم‌عامل برای تنظیم پرچم‌های خاص خط فرمان و فایل‌های اجرایی
ifeq ($(OS),Windows_NT)
    # اضافه کردن تعریف نسخه ویندوز 10 جهت حل خطای هدر httplib.h
    CXXFLAGS += -D_WIN32_WINNT=0x0A00
    LDFLAGS   = -pthread -lws2_32
    RM        = del /Q /F
    EXE_EXT   = .exe
    # پاک‌کردن خطاها در هنگام حذف فایل در ویندوز
    CLEAN_CMD = $(RM) $(TARGETS) $(COMMON_OBJS) *.o src\\models\\*.o src\\services\\*.o src\\storage\\*.o src\\utils\\*.o 2>NUL || true
else
    LDFLAGS   = -pthread
    RM        = rm -f
    EXE_EXT   =
    CLEAN_CMD = $(RM) $(TARGETS) $(COMMON_OBJS) *.o src/models/*.o src/services//*.o src/storage/*.o src/utils/*.o
endif

# تعریف تمامی مسیرهای فایل‌های هسته اصلی
SRC_MODELS   = src/models/account.cpp \
               src/models/branch.cpp \
               src/models/Feesettings.cpp \
               src/models/Transaction.cpp \
               src/models/user.cpp

SRC_SERVICES = src/services/Adminservice.cpp \
               src/services/Bankservice.cpp \
               src/services/userservice.cpp

SRC_STORAGE  = src/storage/storage.cpp

SRC_UTILS    = src/utils/Hash.cpp \
               src/utils/Idgenerator.cpp

COMMON_SRCS  = $(SRC_MODELS) $(SRC_SERVICES) $(SRC_STORAGE) $(SRC_UTILS)
COMMON_OBJS  = $(COMMON_SRCS:.cpp=.o)

ADMIN_CLI_BIN    = Admin$(EXE_EXT)
USER_CLI_BIN     = user$(EXE_EXT)
ADMIN_SERVER_BIN = admin_server$(EXE_EXT)
USER_SERVER_BIN  = user_server$(EXE_EXT)

TARGETS = $(ADMIN_CLI_BIN) $(USER_CLI_BIN) $(ADMIN_SERVER_BIN) $(USER_SERVER_BIN)

all: $(TARGETS)

$(ADMIN_CLI_BIN): Admin.o $(COMMON_OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LDFLAGS)

$(USER_CLI_BIN): user.o $(COMMON_OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LDFLAGS)

$(ADMIN_SERVER_BIN): admin_server.o $(COMMON_OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LDFLAGS)

$(USER_SERVER_BIN): user_server.o $(COMMON_OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LDFLAGS)

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	$(CLEAN_CMD)