// user_server.cpp  —  Phase 4 User HTTP Server
// Port: 47002
// All business logic lives in UserService.
// This file only handles HTTP parsing and JSON I/O.

#include<iostream>
#include<string>
#include<vector>
#include<unordered_map>
#include<ctime>
#include<cstdlib>
#include<iomanip>
#include<sstream>
#include"httplib.h"
#include"json.hpp"
#include"services/userservice.h"
#include"storage/storage.h"
#include"models/user.h"
#include"models/account.h"
#include"models/Transaction.h"
#include"models/branch.h"