//  admin_server.cpp  —  Phase 4 Admin HTTP Server
//  Port: 47001
//  All business logic lives in AdminService + BankService.
//  This file only handles HTTP parsing and JSON I/O.

#include <iostream>
#include <string>
#include <vector>
#include <unordered_map>
#include <ctime>
#include <cstdlib>
#include <iomanip>
#include <sstream>
#include "httplib.h"
#include "json.hpp"
#include "services/Adminservice.h"
#include "services/Bankservice.h"
#include "models/Feesettings.h"
#include "models/account.h"
#include "models/branch.h"
#include "models/Transaction.h"
#include "models/user.h"
#include "storage/storage.h"
#include "utils/Idgenerator.h"
#include "utils/Hash.h"

using namespace std;
using json = nlohmann::json;

struct AdminSession {
    time_t last_active;
};

static unordered_map<string, AdminSession> sessions;

static string generateToken() {
    const string chars =
        "abcdefghijklmnopqrstuvwxyz"
        "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
        "0123456789";
    string token;
    for (int i = 0; i < 32; i++)
        token += chars[rand() % chars.size()];
    return token;
}

static string createSession() {
    string token = generateToken();
    sessions[token] = { time(nullptr) };
    return token;
}

// Returns "" if invalid/expired, else touches last_active and returns token
static string validateSession(const string& token) {
    auto it = sessions.find(token);
    if (it == sessions.end()) return "";
    if (time(nullptr) - it->second.last_active > SESSION_TIMEOUT_MIN * 60) {
        sessions.erase(it);
        return "";
    }
    it->second.last_active = time(nullptr);
    return token;
}

static void destroySession(const string& token) {
    sessions.erase(token);
}

//  JSON response helpers
static string ok(const string& message, const json& data = nullptr) {
    json r;
    r["ok"]      = true;
    r["message"] = message;
    r["data"]    = data;
    return r.dump();
}

static string err(int, const string& code, const string& message) {
    json r;
    r["ok"]              = false;
    r["error"]["code"]   = code;
    r["error"]["message"] = message;
    return r.dump();
}

static string extractToken(const httplib::Request& req) {
    if (!req.has_header("Authorization")) return "";
    string auth = req.get_header_value("Authorization");
    if (auth.rfind("Bearer ", 0) != 0) return "";
    return auth.substr(7);
}

static bool requireAuth(const httplib::Request& req, httplib::Response& res) {
    string raw = extractToken(req);
    if (raw.empty()) {
        res.status = 401;
        res.set_content(err(401, "AUTH_REQUIRED", "Error: Authentication required."), "application/json");
        return false;
    }
    if (validateSession(raw).empty()) {
        res.status = 401;
        res.set_content(err(401, "SESSION_EXPIRED", "Error: Session expired."), "application/json");
        return false;
    }
    return true;
}

//  Parse JSON body safely
static bool parseBody(const httplib::Request& req, httplib::Response& res, json& out) {
    try {
        out = json::parse(req.body);
        return true;
    } catch (...) {
        res.status = 400;
        res.set_content(err(400, "INVALID_REQUEST", "Error: Invalid JSON body."), "application/json");
        return false;
    }
}
