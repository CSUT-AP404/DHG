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


//  Shared data — loaded once, mutated in place
static vector<User>           g_users;
static vector<Account>        g_accounts;
static vector<Branch>         g_branches;
static vector<Transaction>    g_transactions;
static vector<AccountRequest> g_requests;
static vector<PayaRequest>    g_paya;
static int                    g_next_tid = 1000;

static void reloadAll() {
    g_users        = Storage::loadUsers();
    g_accounts     = Storage::loadAccounts();
    g_branches     = Storage::loadBranches();
    g_transactions = Storage::loadTransactions();
    g_requests     = Storage::loadRequests();
    g_paya         = Storage::loadPayaRequests();
    g_next_tid     = 1000;
    for (const auto& t : g_transactions)
        if (t.id > g_next_tid) g_next_tid = t.id;
}

int main (){
     srand((unsigned)time(nullptr));
    cout << fixed << setprecision(2);

    reloadAll();

    // AdminService and BankService hold references to the global vectors
    AdminService adminSvc(g_users, g_requests, g_accounts, g_branches,
                          g_paya, g_transactions, g_next_tid);
    BankService  bankSvc;   // BankService loads its own copies internally (Phase 1/2 CLI path)

    httplib::Server svr;

    // Unknown route handler
    svr.set_error_handler([](const httplib::Request&, httplib::Response& res) {
        if (res.status == 404) {
            res.set_content(err(404, "ENDPOINT_NOT_FOUND", "Error: Endpoint not found."),
                            "application/json");
        }
    });

    // GET /ping
    svr.Get("/ping", [](const httplib::Request&, httplib::Response& res) {
        json data; data["server"] = "admin";
        res.status = 200;
        res.set_content(ok("pong", data), "application/json");
    });

    //  AUTH

    // POST /admin/auth/login
    svr.Post("/admin/auth/login", [](const httplib::Request& req, httplib::Response& res) {
        json body;
        if (!parseBody(req, res, body)) return;
        if (!body.contains("username") || !body.contains("password")) {
            res.status = 400;
            res.set_content(err(400, "INVALID_REQUEST", "Error: Missing username or password."),
                            "application/json");
            return;
        }
        string username = body["username"].get<string>();
        string password = body["password"].get<string>();
        if (username != ADMIN_USERNAME || password != ADMIN_PASSWORD) {
            res.status = 401;
            res.set_content(err(401, "INVALID_CREDENTIALS", "Error: Invalid credentials."),
                            "application/json");
            return;
        }
        string token = createSession();
        json data;
        data["token"]      = token;
        data["token_type"] = "Bearer";
        res.status = 200;
        res.set_content(ok("Admin logged in.", data), "application/json");
    });

    // DELETE /admin/auth/session
    svr.Delete("/admin/auth/session", [](const httplib::Request& req, httplib::Response& res) {
        if (!requireAuth(req, res)) return;
        destroySession(extractToken(req));
        res.status = 200;
        res.set_content(ok("Admin logged out.", nullptr), "application/json");
    });

    //  BRANCHES

    // POST /admin/branches
    svr.Post("/admin/branches", [&](const httplib::Request& req, httplib::Response& res) {
        if (!requireAuth(req, res)) return;
        json body;
        if (!parseBody(req, res, body)) return;
        if (!body.contains("name") || !body["name"].is_string()) {
            res.status = 400;
            res.set_content(err(400, "INVALID_REQUEST", "Error: Missing branch name."),
                            "application/json");
            return;
        }
        string name = body["name"].get<string>();
        // Derive next branch id
        int next_bid = 0;
        for (const auto& b : g_branches) if (b.id > next_bid) next_bid = b.id;
        next_bid = IdGenerator::generate_BranchId(next_bid);
        Branch b(next_bid, name);
        g_branches.push_back(b);
        Storage::saveBranches(g_branches);

        json data;
        data["branch_id"] = next_bid;
        data["name"]      = name;
        res.status = 200;
        res.set_content(ok("Branch created.", data), "application/json");
    });

    // GET /admin/branches
    svr.Get("/admin/branches", [&](const httplib::Request& req, httplib::Response& res) {
        if (!requireAuth(req, res)) return;
        json arr = json::array();
        for (const auto& b : g_branches) {
            json item;
            item["branch_id"] = b.id;
            item["name"]      = b.name;
            arr.push_back(item);
        }
        res.status = 200;
        res.set_content(ok("Branches retrieved.", arr), "application/json");
    });

    // GET /admin/branches/{branch_id}/dashboard
    svr.Get(R"(/admin/branches/(\d+)/dashboard)",
            [&](const httplib::Request& req, httplib::Response& res) {
        if (!requireAuth(req, res)) return;
        int bid = stoi(req.matches[1]);

        // Find branch
        Branch* branch = nullptr;
        for (auto& b : g_branches) if (b.id == bid) { branch = &b; break; }
        if (!branch) {
            res.status = 404;
            res.set_content(err(404, "BRANCH_NOT_FOUND", "Error: Branch not found."),
                            "application/json");
            return;
        }

        int active = 0, pending = 0, rejected = 0;
        string today = [](){
            time_t now = time(0); tm* t = localtime(&now);
            char buf[11]; strftime(buf, 11, "%Y-%m-%d", t);
            return string(buf);
        }();

        for (const auto& a : g_accounts)
            if (a.branch_id == bid && a.is_active) active++;
        for (const auto& r : g_requests) {
            if (r.branch_id != bid) continue;
            if (r.status == "PENDING") pending++;
            if (r.status == "REJECTED" && r.date.size() >= 10 && r.date.substr(0,10) == today)
                rejected++;
        }

        json data;
        data["branch_id"]        = bid;
        data["name"]             = branch->name;
        data["active_accounts"]  = active;
        data["pending_requests"] = pending;
        data["rejected_today"]   = rejected;
        res.status = 200;
        res.set_content(ok("Branch dashboard retrieved.", data), "application/json");
    });

    //  ACCOUNTS

    // GET /admin/accounts
    svr.Get("/admin/accounts", [&](const httplib::Request& req, httplib::Response& res) {
        if (!requireAuth(req, res)) return;
        json arr = json::array();
        for (const auto& a : g_accounts) {
            json item;
            item["account_number"]      = a.number;
            item["branch_id"]           = a.branch_id;
            item["owner_national_code"] = a.owner_national_code;
            item["iban"]                = a.iban;
            item["balance"]             = a.balance;
            item["status"]              = a.is_active ? "ACTIVE" : "CLOSED";
            arr.push_back(item);
        }
        res.status = 200;
        res.set_content(ok("Accounts retrieved.", arr), "application/json");
    });
    
    // POST /admin/accounts  (create account directly)
    svr.Post("/admin/accounts", [&](const httplib::Request& req, httplib::Response& res) {
        if (!requireAuth(req, res)) return;
        json body;
        if (!parseBody(req, res, body)) return;
        if (!body.contains("branch_id") || !body.contains("owner_national_code") ||
            !body.contains("account_password")) {
            res.status = 400;
            res.set_content(err(400, "INVALID_REQUEST", "Error: Missing required fields."),
                            "application/json");
            return;
        }
        int    bid  = body["branch_id"].get<int>();
        string nc   = body["owner_national_code"].get<string>();
        string pw   = body["account_password"].get<string>();

        // Validate branch exists
        bool branch_ok = false;
        for (const auto& b : g_branches) if (b.id == bid) { branch_ok = true; break; }
        if (!branch_ok) {
            res.status = 404;
            res.set_content(err(404, "BRANCH_NOT_FOUND", "Error: Branch not found."),
                            "application/json");
            return;
        }
        // Validate user exists
        bool user_ok = false;
        for (const auto& u : g_users) if (u.national_code == nc) { user_ok = true; break; }
        if (!user_ok) {
            res.status = 404;
            res.set_content(err(404, "USER_NOT_FOUND", "Error: User not found."),
                            "application/json");
            return;
        }
        // Check conflict
        for (const auto& r : g_requests)
            if (r.national_code == nc && r.branch_id == bid &&
                (r.status == "PENDING" || r.status == "APPROVED")) {
                res.status = 409;
                res.set_content(err(409, "ACCOUNT_CONFLICT",
                    "Error: User already has a pending or active account in this branch."),
                    "application/json");
                return;
            }
        for (const auto& a : g_accounts)
            if (a.owner_national_code == nc && a.branch_id == bid) {
                res.status = 409;
                res.set_content(err(409, "ACCOUNT_CONFLICT",
                    "Error: User already has an account in this branch."),
                    "application/json");
                return;
            }

        // Generate account number
        int next_seq = 0;
        for (const auto& a : g_accounts) {
            const string& num = a.number;
            if (num.size() >= 4) {
                try { int s = stoi(num.substr(num.size()-4)); if (s > next_seq) next_seq = s; }
                catch (...) {}
            }
        }
        next_seq = IdGenerator::generate_AccountSeq(next_seq);
        string acc_num;
        do { acc_num = IdGenerator::generate_AccountNumber(bid, next_seq); }
        while ([&]() {
            for (const auto& a : g_accounts) if (a.number == acc_num) return true;
            return false;
        }());

        Account acc(acc_num, nc, bid, Hash::generate_Password(pw));
        g_accounts.push_back(acc);
        Storage::saveAccounts(g_accounts);

        json data;
        data["account_number"]      = acc_num;
        data["branch_id"]           = bid;
        data["owner_national_code"] = nc;
        data["iban"]                = acc.iban;
        data["balance"]             = 0.0;
        data["status"]              = "ACTIVE";
        res.status = 200;
        res.set_content(ok("Account created.", data), "application/json");
    });

    // PATCH /admin/accounts/{account_number}/status
    svr.Patch(R"(/admin/accounts/([^/]+)/status)",
              [&](const httplib::Request& req, httplib::Response& res) {
        if (!requireAuth(req, res)) return;
        string acc_num = req.matches[1];
        json body;
        if (!parseBody(req, res, body)) return;
        if (!body.contains("status")) {
            res.status = 400;
            res.set_content(err(400, "INVALID_REQUEST", "Error: Missing status field."),
                            "application/json");
            return;
        }
        string new_status = body["status"].get<string>();
        if (new_status != "ACTIVE" && new_status != "CLOSED") {
            res.status = 422;
            res.set_content(err(422, "INVALID_ACCOUNT_STATUS",
                "Error: Status must be ACTIVE or CLOSED."), "application/json");
            return;
        }

        Account* acc = nullptr;
        for (auto& a : g_accounts) if (a.number == acc_num) { acc = &a; break; }
        if (!acc) {
            res.status = 404;
            res.set_content(err(404, "ACCOUNT_NOT_FOUND", "Error: Account not found."),
                            "application/json");
            return;
        }
        acc->is_active = (new_status == "ACTIVE");
        Storage::saveAccounts(g_accounts);

        json data;
        data["account_number"] = acc_num;
        data["status"]         = new_status;
        res.status = 200;
        res.set_content(ok("Account status updated.", data), "application/json");
    });

}
