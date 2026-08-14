#include<mutex>
#include <iostream>
#include <string>
#include <vector>
#include <unordered_map>
#include <ctime>
#include <cstdlib>
#include <iomanip>
#include <sstream>
#include "include/httplib.h"
#include "include/json.hpp"
#include "include/services/Adminservice.h"
#include "include/services/Bankservice.h"
#include "include/models/Feesettings.h"
#include "include/models/account.h"
#include "include/models/branch.h"
#include "include/models/Transaction.h"
#include "include/models/user.h"
#include "include/storage/storage.h"
#include "include/utils/Idgenerator.h"
#include "include/utils/Hash.h"
#include <mutex>

using namespace std;

static std::recursive_mutex g_server_mutex;
using json = nlohmann::json;


//  Configuration
static const int    ADMIN_PORT          = 47001;
static const string ADMIN_USERNAME      = "admin";
static const string ADMIN_PASSWORD      = "admin1234";
static const int    SESSION_TIMEOUT_MIN = 15;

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
    svr.new_task_queue = []() { return new httplib::ThreadPool(12); };

    // Unknown route handler
    svr.set_error_handler([](const httplib::Request&, httplib::Response& res) {
        if (res.status == 404) {
            res.set_content(err(404, "ENDPOINT_NOT_FOUND", "Error: Endpoint not found."),
                            "application/json");
        }
    });

    // GET /ping
    svr.Get("/ping", [](const httplib::Request&, httplib::Response& res) {
    std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        json data; data["server"] = "admin";
        res.status = 200;
        res.set_content(ok("pong", data), "application/json");
    });

    //  AUTH

    // POST /admin/auth/login
    svr.Post("/admin/auth/login", [](const httplib::Request& req, httplib::Response& res) {
    std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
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
    std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        if (!requireAuth(req, res)) return;
        destroySession(extractToken(req));
        res.status = 200;
        res.set_content(ok("Admin logged out.", nullptr), "application/json");
    });

    //  BRANCHES

    // POST /admin/branches
    svr.Post("/admin/branches", [&](const httplib::Request& req, httplib::Response& res) {
    std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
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
    std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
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
    std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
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
    std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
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
    
    // DELETE /admin/accounts/{account_number}
    svr.Delete(R"(/admin/accounts/([^/]+))",
               [&](const httplib::Request& req, httplib::Response& res) {
        if (!requireAuth(req, res)) return;
        string acc_num = req.matches[1];

        bool found = false;
        vector<Account> remaining;
        for (const auto& a : g_accounts) {
            if (a.number == acc_num) { found = true; continue; }
            remaining.push_back(a);
        }
        if (!found) {
            res.status = 404;
            res.set_content(err(404, "ACCOUNT_NOT_FOUND", "Error: Account not found."),
                            "application/json");
            return;
        }
        g_accounts = remaining;
        // Remove related transactions
        vector<Transaction> rem_t;
        for (const auto& t : g_transactions)
            if (t.from_acc != acc_num && t.to_acc != acc_num) rem_t.push_back(t);
        g_transactions = rem_t;
        Storage::saveAccounts(g_accounts);
        Storage::saveTransactions(g_transactions);

        json data;
        data["account_number"] = acc_num;
        res.status = 200;
        res.set_content(ok("Account deleted.", data), "application/json");
    });

    //  ADMIN FINANCIAL OPERATIONS

    static auto now_str = []() {
        time_t now = time(0); tm* t = localtime(&now);
        char buf[20]; strftime(buf, 20, "%Y-%m-%d %H:%M:%S", t);
        return string(buf);
    };

    // POST /admin/accounts/{account_number}/deposits
    svr.Post(R"(/admin/accounts/([^/]+)/deposits)",
             [&](const httplib::Request& req, httplib::Response& res) {
        if (!requireAuth(req, res)) return;
        string acc_num = req.matches[1];
        json body;
        if (!parseBody(req, res, body)) return;
        if (!body.contains("amount")) {
            res.status = 400;
            res.set_content(err(400, "INVALID_REQUEST", "Error: Missing amount."),
                            "application/json");
            return;
        }
        double amount = body["amount"].get<double>();
        if (amount <= 0) {
            res.status = 422;
            res.set_content(err(422, "AMOUNT_MUST_BE_POSITIVE", "Error: Amount must be positive."),
                            "application/json");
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
        acc->balance += amount;
        g_next_tid++;
        g_transactions.push_back(Transaction(g_next_tid, "DEPOSIT", "", acc_num,
                                             amount, now_str(), acc->balance));
        Storage::saveAccounts(g_accounts);
        Storage::saveTransactions(g_transactions);

        // Update owner score (+1 for deposit per contract)
        for (auto& u : g_users)
            if (u.national_code == acc->owner_national_code) { u.changeScore(1); break; }
        Storage::saveUsers(g_users);

        json data;
        data["transaction_id"] = g_next_tid;
        data["new_balance"]    = acc->balance;
        res.status = 200;
        res.set_content(ok("Deposit successful.", data), "application/json");
    });

    // POST /admin/accounts/{account_number}/withdrawals
    svr.Post(R"(/admin/accounts/([^/]+)/withdrawals)",
             [&](const httplib::Request& req, httplib::Response& res) {
        if (!requireAuth(req, res)) return;
        string acc_num = req.matches[1];
        json body;
        if (!parseBody(req, res, body)) return;
        if (!body.contains("amount")) {
            res.status = 400;
            res.set_content(err(400, "INVALID_REQUEST", "Error: Missing amount."),
                            "application/json");
            return;
        }
        double amount = body["amount"].get<double>();
        if (amount <= 0) {
            res.status = 422;
            res.set_content(err(422, "AMOUNT_MUST_BE_POSITIVE", "Error: Amount must be positive."),
                            "application/json");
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
        if (amount > acc->balance) {
            res.status = 422;
            res.set_content(err(422, "INSUFFICIENT_FUNDS", "Error: Insufficient funds."),
                            "application/json");
            return;
        }
        acc->balance -= amount;
        g_next_tid++;
        g_transactions.push_back(Transaction(g_next_tid, "WITHDRAWAL", acc_num, "",
                                             amount, now_str(), acc->balance));
        Storage::saveAccounts(g_accounts);
        Storage::saveTransactions(g_transactions);

        json data;
        data["transaction_id"] = g_next_tid;
        data["new_balance"]    = acc->balance;
        res.status = 200;
        res.set_content(ok("Withdrawal successful.", data), "application/json");
    });

    // POST /admin/transfers
    svr.Post("/admin/transfers", [&](const httplib::Request& req, httplib::Response& res) {
    std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        if (!requireAuth(req, res)) return;
        json body;
        if (!parseBody(req, res, body)) return;
        if (!body.contains("from_account") || !body.contains("to_account") ||
            !body.contains("amount")) {
            res.status = 400;
            res.set_content(err(400, "INVALID_REQUEST", "Error: Missing required fields."),
                            "application/json");
            return;
        }
        string from   = body["from_account"].get<string>();
        string to     = body["to_account"].get<string>();
        double amount = body["amount"].get<double>();

        if (amount <= 0) {
            res.status = 422;
            res.set_content(err(422, "AMOUNT_MUST_BE_POSITIVE", "Error: Amount must be positive."),
                            "application/json");
            return;
        }
        Account* src = nullptr; Account* dst = nullptr;
        for (auto& a : g_accounts) {
            if (a.number == from) src = &a;
            if (a.number == to)   dst = &a;
        }
        if (!src) {
            res.status = 404;
            res.set_content(err(404, "SOURCE_ACCOUNT_NOT_FOUND",
                "Error: Source account not found."), "application/json");
            return;
        }
        if (!dst) {
            res.status = 404;
            res.set_content(err(404, "DESTINATION_ACCOUNT_NOT_FOUND",
                "Error: Destination account not found."), "application/json");
            return;
        }
        if (amount > src->balance) {
            res.status = 422;
            res.set_content(err(422, "INSUFFICIENT_FUNDS", "Error: Insufficient funds."),
                            "application/json");
            return;
        }
        src->balance -= amount;
        dst->balance += amount;
        g_next_tid++;
        g_transactions.push_back(Transaction(g_next_tid, "TRANSFER", from, to,
                                             amount, now_str(), src->balance));
        Storage::saveAccounts(g_accounts);
        Storage::saveTransactions(g_transactions);

        json data;
        data["transaction_id"] = g_next_tid;
        data["amount"]         = amount;
        res.status = 200;
        res.set_content(ok("Transfer successful.", data), "application/json");
    });

    // GET /admin/accounts/{account_number}/balance
    svr.Get(R"(/admin/accounts/([^/]+)/balance)",
            [&](const httplib::Request& req, httplib::Response& res) {
        if (!requireAuth(req, res)) return;
        string acc_num = req.matches[1];
        Account* acc = nullptr;
        for (auto& a : g_accounts) if (a.number == acc_num) { acc = &a; break; }
        if (!acc) {
            res.status = 404;
            res.set_content(err(404, "ACCOUNT_NOT_FOUND", "Error: Account not found."),
                            "application/json");
            return;
        }
        json data;
        data["account_number"] = acc_num;
        data["balance"]        = acc->balance;
        res.status = 200;
        res.set_content(ok("Balance retrieved.", data), "application/json");
    });

    // GET /admin/accounts/{account_number}/transactions
    svr.Get(R"(/admin/accounts/([^/]+)/transactions)",
            [&](const httplib::Request& req, httplib::Response& res) {
        if (!requireAuth(req, res)) return;
        string acc_num = req.matches[1];

        bool acc_exists = false;
        for (const auto& a : g_accounts) if (a.number == acc_num) { acc_exists = true; break; }
        if (!acc_exists) {
            res.status = 404;
            res.set_content(err(404, "ACCOUNT_NOT_FOUND", "Error: Account not found."),
                            "application/json");
            return;
        }
        json arr = json::array();
        for (const auto& t : g_transactions) {
            if (t.from_acc != acc_num && t.to_acc != acc_num) continue;
            json item;
            item["transaction_id"] = t.id;
            item["timestamp"]      = t.date;
            item["type"]           = t.type;
            item["amount"]         = t.amount;
            item["balance_after"]  = t.balance_after;
            item["from_account"]   = t.from_acc.empty() ? json(nullptr) : json(t.from_acc);
            item["to_account"]     = t.to_acc.empty()   ? json(nullptr) : json(t.to_acc);
            arr.push_back(item);
        }
        res.status = 200;
        res.set_content(ok("Transactions retrieved.", arr), "application/json");
    });
    
    //  ACCOUNT-OPENING REQUESTS

    // GET /admin/branches/{branch_id}/account-requests
    svr.Get(R"(/admin/branches/(\d+)/account-requests)",
            [&](const httplib::Request& req, httplib::Response& res) {
        if (!requireAuth(req, res)) return;
        int bid = stoi(req.matches[1]);

        bool branch_ok = false;
        for (const auto& b : g_branches) if (b.id == bid) { branch_ok = true; break; }
        if (!branch_ok) {
            res.status = 404;
            res.set_content(err(404, "BRANCH_NOT_FOUND", "Error: Branch not found."),
                            "application/json");
            return;
        }

        json arr = json::array();
        for (const auto& r : g_requests) {
            if (r.branch_id != bid || r.status != "PENDING") continue;
            json item;
            item["request_id"]    = r.id;
            item["national_code"] = r.national_code;
            item["branch_id"]     = r.branch_id;
            item["timestamp"]     = r.date;
            item["status"]        = r.status;
            arr.push_back(item);
        }
        string msg = arr.empty() ? "No pending requests for this branch."
                                 : "Account requests retrieved.";
        res.status = 200;
        res.set_content(ok(msg, arr), "application/json");
    });

    // POST /admin/account-requests/{request_id}/approve
    svr.Post(R"(/admin/account-requests/(\d+)/approve)",
             [&](const httplib::Request& req, httplib::Response& res) {
        if (!requireAuth(req, res)) return;
        int rid = stoi(req.matches[1]);

        AccountRequest* r = nullptr;
        for (auto& rq : g_requests) if (rq.id == rid) { r = &rq; break; }
        if (!r) {
            res.status = 404;
            res.set_content(err(404, "REQUEST_NOT_FOUND", "Error: Request not found."),
                            "application/json");
            return;
        }
        if (r->status != "PENDING") {
            res.status = 422;
            res.set_content(err(422, "REQUEST_NOT_PENDING", "Error: Request is not pending."),
                            "application/json");
            return;
        }
        r->status = "APPROVED";
        r->date   = now_str();
        Storage::saveRequests(g_requests);

        json data;
        data["request_id"] = rid;
        data["status"]     = "APPROVED";
        res.status = 200;
        res.set_content(ok("Request approved. Waiting for user activation.", data),
                        "application/json");
    });

    // POST /admin/account-requests/{request_id}/reject
    svr.Post(R"(/admin/account-requests/(\d+)/reject)",
             [&](const httplib::Request& req, httplib::Response& res) {
        if (!requireAuth(req, res)) return;
        int rid = stoi(req.matches[1]);
        json body;
        if (!parseBody(req, res, body)) return;
        if (!body.contains("reason")) {
            res.status = 400;
            res.set_content(err(400, "INVALID_REQUEST", "Error: Missing rejection reason."),
                            "application/json");
            return;
        }
        string reason = body["reason"].get<string>();

        AccountRequest* r = nullptr;
        for (auto& rq : g_requests) if (rq.id == rid) { r = &rq; break; }
        if (!r) {
            res.status = 404;
            res.set_content(err(404, "REQUEST_NOT_FOUND", "Error: Request not found."),
                            "application/json");
            return;
        }
        if (r->status != "PENDING") {
            res.status = 422;
            res.set_content(err(422, "REQUEST_NOT_PENDING", "Error: Request is not pending."),
                            "application/json");
            return;
        }
        r->status = "REJECTED";
        r->reason = reason;
        r->date   = now_str();
        Storage::saveRequests(g_requests);

        json data;
        data["request_id"] = rid;
        data["status"]     = "REJECTED";
        data["reason"]     = reason;
        res.status = 200;
        res.set_content(ok("Request rejected.", data), "application/json");
    });

    //  PAYA

    // GET /admin/transfers/paya
    svr.Get("/admin/transfers/paya", [&](const httplib::Request& req, httplib::Response& res) {
    std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        if (!requireAuth(req, res)) return;
        json arr = json::array();
        for (const auto& p : g_paya) {
            json item;
            item["paya_id"]          = p.id;
            item["from_account"]     = p.from_account;
            item["destination_iban"] = p.destination_iban;
            item["amount"]           = p.amount;
            item["status"]           = p.status;
            arr.push_back(item);
        }
        res.status = 200;
        res.set_content(ok("Paya requests retrieved.", arr), "application/json");
    });

    // POST /admin/transfers/paya/{paya_id}/approve
    svr.Post(R"(/admin/transfers/paya/(\d+)/approve)",
             [&](const httplib::Request& req, httplib::Response& res) {
        if (!requireAuth(req, res)) return;
        int pid = stoi(req.matches[1]);

        PayaRequest* p = nullptr;
        for (auto& pr : g_paya) if (pr.id == pid) { p = &pr; break; }
        if (!p) {
            res.status = 404;
            res.set_content(err(404, "PAYA_REQUEST_NOT_FOUND", "Error: Paya request not found."),
                            "application/json");
            return;
        }
        if (p->status != "PENDING") {
            res.status = 422;
            res.set_content(err(422, "PAYA_REQUEST_NOT_PENDING",
                "Error: Paya request is not pending."), "application/json");
            return;
        }

        // Find destination by IBAN
        string clean_iban = p->destination_iban;
        clean_iban.erase(remove(clean_iban.begin(), clean_iban.end(), ' '), clean_iban.end());

        Account* dst = nullptr;
        for (auto& a : g_accounts) {
            string ci = a.iban;
            ci.erase(remove(ci.begin(), ci.end(), ' '), ci.end());
            if (ci == clean_iban) { dst = &a; break; }
        }
        if (!dst) {
            res.status = 404;
            res.set_content(err(404, "ACCOUNT_NOT_FOUND",
                "Error: Destination account not found."), "application/json");
            return;
        }

        dst->balance += p->amount;
        g_next_tid++;
        g_transactions.push_back(Transaction(g_next_tid, "PAYA",
                                             p->from_account, p->destination_iban,
                                             p->amount, now_str(), dst->balance));
        p->status         = "COMPLETED";
        p->transaction_id = g_next_tid;

        Storage::saveAccounts(g_accounts);
        Storage::saveTransactions(g_transactions);
        Storage::savePayaRequests(g_paya);

        json data;
        data["paya_id"]        = pid;
        data["status"]         = "COMPLETED";
        data["transaction_id"] = g_next_tid;
        res.status = 200;
        res.set_content(ok("Paya approved.", data), "application/json");
    });

    // POST /admin/transfers/paya/{paya_id}/reject
    svr.Post(R"(/admin/transfers/paya/(\d+)/reject)",
             [&](const httplib::Request& req, httplib::Response& res) {
        if (!requireAuth(req, res)) return;
        int pid = stoi(req.matches[1]);

        PayaRequest* p = nullptr;
        for (auto& pr : g_paya) if (pr.id == pid) { p = &pr; break; }
        if (!p) {
            res.status = 404;
            res.set_content(err(404, "PAYA_REQUEST_NOT_FOUND", "Error: Paya request not found."),
                            "application/json");
            return;
        }
        if (p->status != "PENDING") {
            res.status = 422;
            res.set_content(err(422, "PAYA_REQUEST_NOT_PENDING",
                "Error: Paya request is not pending."), "application/json");
            return;
        }

        // Return money to source
        for (auto& a : g_accounts)
            if (a.number == p->from_account) { a.balance += p->amount; break; }
        p->status = "REJECTED";

        Storage::saveAccounts(g_accounts);
        Storage::savePayaRequests(g_paya);

        json data;
        data["paya_id"] = pid;
        data["status"]  = "REJECTED";
        res.status = 200;
        res.set_content(ok("Paya rejected. Amount returned to source account.", data),
                        "application/json");
    });
  //  FEES

    // PUT /admin/fees
    svr.Put("/admin/fees", [&](const httplib::Request& req, httplib::Response& res) {
    std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        if (!requireAuth(req, res)) return;
        json body;
        if (!parseBody(req, res, body)) return;
        if (!body.contains("transfer_fee") || !body.contains("balance_inquiry_fee")) {
            res.status = 400;
            res.set_content(err(400, "INVALID_REQUEST", "Error: Missing fee fields."),
                            "application/json");
            return;
        }
        double tf  = body["transfer_fee"].get<double>();
        double bif = body["balance_inquiry_fee"].get<double>();
        if (tf < 0 || bif < 0) {
            res.status = 422;
            res.set_content(err(422, "INVALID_FEE_AMOUNT", "Error: Fee cannot be negative."),
                            "application/json");
            return;
        }
        adminSvc.setTransferFee(tf);
        adminSvc.setBalanceInquiryFee(bif);

        json data;
        data["transfer_fee"]         = tf;
        data["balance_inquiry_fee"]  = bif;
        res.status = 200;
        res.set_content(ok("Fees updated.", data), "application/json");
    });

    // GET /admin/fees
    svr.Get("/admin/fees", [&](const httplib::Request& req, httplib::Response& res) {
    std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        if (!requireAuth(req, res)) return;
        FeeSettings fees = adminSvc.showFees();
        json data;
        data["transfer_fee"]        = fees.transfer_fee;
        data["balance_inquiry_fee"] = fees.balance_inquiry_fee;
        res.status = 200;
        res.set_content(ok("Fees retrieved.", data), "application/json");
    });
     //  RANKINGS

    // GET /admin/rankings
    svr.Get("/admin/rankings", [&](const httplib::Request& req, httplib::Response& res) {
    std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        if (!requireAuth(req, res)) return;

        if (g_users.empty()) {
            res.status = 200;
            res.set_content(ok("No users available.", json::array()), "application/json");
            return;
        }

        // Sort: higher score first; equal score → earlier registration (lower index)
        vector<size_t> indices(g_users.size());
        iota(indices.begin(), indices.end(), 0);
        stable_sort(indices.begin(), indices.end(), [&](size_t a, size_t b) {
            return g_users[a].score > g_users[b].score;
        });

        json arr = json::array();
        for (size_t rank = 0; rank < indices.size(); rank++) {
            const User& u = g_users[indices[rank]];
            json item;
            item["rank"]          = (int)(rank + 1);
            item["national_code"] = u.national_code;
            item["score"]         = u.score;
            item["level"]         = u.getLevel();
            arr.push_back(item);
        }
        res.status = 200;
        res.set_content(ok("Rankings retrieved.", arr), "application/json");
    });
  //  OPTIONAL: reset + clear history

    // POST /admin/system/reset
    svr.Post("/admin/system/reset", [&](const httplib::Request& req, httplib::Response& res) {
    std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        if (!requireAuth(req, res)) return;
        g_users.clear();
        g_accounts.clear();
        g_branches.clear();
        g_transactions.clear();
        g_requests.clear();
        g_paya.clear();
        g_next_tid = 1000;
        Storage::saveUsers(g_users);
        Storage::saveAccounts(g_accounts);
        Storage::saveBranches(g_branches);
        Storage::saveTransactions(g_transactions);
        Storage::saveRequests(g_requests);
        Storage::savePayaRequests(g_paya);
        sessions.clear();
        res.status = 200;
        res.set_content(ok("System reset completed.", nullptr), "application/json");
    });

    // DELETE /admin/history
    svr.Delete("/admin/history", [&](const httplib::Request& req, httplib::Response& res) {
    std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        if (!requireAuth(req, res)) return;
        g_transactions.clear();
        Storage::saveTransactions(g_transactions);
        res.status = 200;
        res.set_content(ok("Transaction history cleared.", nullptr), "application/json");
    });
    
    
    // Start


    cout << "Admin server listening on 127.0.0.1:" << ADMIN_PORT << endl;
    svr.listen("127.0.0.1", ADMIN_PORT);
    return 0;


}
