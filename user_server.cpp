#include<iostream>
#include<string>
#include<vector>
#include<unordered_map>
#include<ctime>
#include<cstdlib>
#include<iomanip>
#include<sstream>
#include<mutex> 
#include"include/httplib.h"
#include"include/json.hpp"
#include"include/services/userservice.h"
#include"include/storage/storage.h"
#include"include/models/user.h"
#include"include/models/account.h"
#include"include/models/Transaction.h"
#include"include/models/branch.h"


using namespace std;
using json=nlohmann::json;

static std::recursive_mutex g_server_mutex;

static const int USER_PORT= 47002;
static const int SESSION_TIMEOUT_MIN = 15;

// -- Session store ------------------------------------------------------------─
struct UserSession{
    string national_code;
    time_t last_active;
};
static unordered_map<string, UserSession> sessions;

static string generateToken(){
    static const string chars= "abcdefghijklmnopqrstuvwxyz"
                                 "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
                                 "0123456789";
    string token;
    for(int i = 0; i < 32; i++)
         token += chars[rand() % chars.size()];
    return token;
}

static string createSession(const string& nc){
    std::lock_guard<std::recursive_mutex> lock(g_server_mutex); 
    for(auto it = sessions.begin(); it != sessions.end(); ) {
        if(it->second.national_code == nc)
            it = sessions.erase(it);
        else
            ++it;
    }
    string token = generateToken();
    sessions[token]= {nc, time(nullptr)};
        return token;
}

static string validateSession(const string& token){
    std::lock_guard<std::recursive_mutex> lock(g_server_mutex); 
    auto it = sessions.find(token);
    if(it == sessions.end())
        return "";
       if(time(nullptr) - it->second.last_active > SESSION_TIMEOUT_MIN * 60){
        sessions.erase(it);
        return "";
    }
    it->second.last_active = time(nullptr);
       return it->second.national_code;
}

static void destroySession(const string& token){
    std::lock_guard<std::recursive_mutex> lock(g_server_mutex); // Lock-protected
    sessions.erase(token);
}

// -- JSON response helpers -------------------------------
static string ok(const string& message, const json& data = nullptr){
    json r;
    r["ok"] = true;
    r["message"] = message;
    r["data"] = data;
    return r.dump();
}

static string err(int, const string& code, const string& message){
    json r;
    r["ok"] = false;
    r["error"]["code"] = code;
    r["error"]["message"] = message;
         return r.dump();
}

static string extractToken(const httplib::Request& req){
    if(!req.has_header("Authorization"))
        return "";
    string auth = req.get_header_value("Authorization");
       if(auth.rfind("Bearer ", 0) != 0)
        return "";
    return auth.substr(7);
}

static string requireAuth(const httplib::Request& req, httplib::Response& res) {
    std::lock_guard<std::recursive_mutex> lock(g_server_mutex); // Protect session map read
    string raw = extractToken(req);
    if(raw.empty()) {
        res.status = 401;
             res.set_content(err(401, "AUTH_REQUIRED", "Error: Authentication required."), "application/json");
        return "";
    }
    string nc = validateSession(raw);
    if(nc.empty()) {
          res.status = 401;
        res.set_content(err(401, "SESSION_EXPIRED", "Error: Session expired."), "application/json");
                  return "";
                }
    return nc;
}

static bool parseBody(const httplib::Request& req, httplib::Response& res, json& out){
    try{
        out = json::parse(req.body);
        return true;
    }catch (...) {
        res.status = 400;
          res.set_content(err(400, "INVALID_REQUEST", "Error: Invalid JSON body."), "application/json");
            return false;
    }
}

// -- stdout capture ------------------------------------------------------------
struct Cap{
    ostringstream buf;
    streambuf* old;
    Cap(){
        old = cout.rdbuf(buf.rdbuf());
    }
    ~Cap(){
        cout.rdbuf(old);
    }
    string get(){
        return buf.str();
    }
};

static string stripD(const string& s){
    string r;
    for (char c : s)
        if (c != '-')
            r += c;
    return r;
}

// -- Error code mapper ------------------------------------
static pair<int, string> mapErr(const string& out){
    if (out.find("User already exists") != string::npos)     return {409, "USER_ALREADY_EXISTS"};
    if (out.find("User already logged") != string::npos) return {409, "USER_ALREADY_EXISTS"};
    if (out.find("Invalid national code") != string::npos)    return {400, "INVALID_NATIONAL_CODE"};
    if (out.find("User not found") != string::npos)    return {401, "INVALID_CREDENTIALS"};
    if (out.find("Wrong user password") != string::npos)   return {422, "WRONG_USER_PASSWORD"};
    if (out.find("Wrong account password") != string::npos)   return {422, "WRONG_ACCOUNT_PASSWORD"};
    if (out.find("Source account not found") != string::npos)   return {404, "SOURCE_ACCOUNT_NOT_FOUND"};
    if (out.find("Destination account not found") != string::npos)return {404, "DESTINATION_ACCOUNT_NOT_FOUND"};
    if (out.find("Account not found") != string::npos)      return {404, "ACCOUNT_NOT_FOUND"};
    if (out.find("Branch not found") != string::npos)      return {404, "BRANCH_NOT_FOUND"};
    if (out.find("Request not found") != string::npos)    return {404, "REQUEST_NOT_FOUND"};
    if (out.find("does not belong") != string::npos)     return {403, "ACCOUNT_ACCESS_DENIED"};
    if (out.find("belong to user") != string::npos)    return {403, "ACCOUNT_ACCESS_DENIED"};
    if (out.find("Request does not belong") != string::npos)   return {403, "REQUEST_ACCESS_DENIED"};
    if (out.find("Insufficient funds") != string::npos)  return {422, "INSUFFICIENT_FUNDS"};
    if (out.find("balance is positive") != string::npos)  return {422, "ACCOUNT_BALANCE_POSITIVE"};
    if (out.find("User has accounts") != string::npos)     return {422, "USER_HAS_ACCOUNTS"};
    if (out.find("limit exceeded") != string::npos)  return {422, "TRANSACTION_LIMIT_EXCEEDED"};
    if (out.find("OTP expired") != string::npos)   return {422, "OTP_EXPIRED"};
    if (out.find("Invalid OTP") != string::npos)     return {422, "INVALID_OTP"};
    if (out.find("Invalid destination IBAN") != string::npos)     return {422, "INVALID_DESTINATION_IBAN"};
    if (out.find("not approved") != string::npos)      return {422, "REQUEST_NOT_APPROVED"};
    if (out.find("not cancellable") != string::npos)        return {422, "REQUEST_NOT_CANCELLABLE"};
    if (out.find("not pending") != string::npos)    return {422, "REQUEST_NOT_PENDING"};
    if (out.find("already have") != string::npos)     return {409, "ACCOUNT_REQUEST_CONFLICT"};
    if (out.find("Amount must be positive") != string::npos)   return {422, "AMOUNT_MUST_BE_POSITIVE"};
    if (out.find("No branches") != string::npos)       return {404, "BRANCH_NOT_FOUND"};
    return {400, "INVALID_REQUEST"};
}

// -- Output parsers ------------------------------------------------------------
static int parseTxnId(const string& out) {
    auto p = out.find("Transaction ID: ");
    if (p == string::npos) return -1;
    try {
        return stoi(out.substr(p + 15));
    } catch (...) {
        return -1;
    }
}

static double parseNewBalance(const string& out) {
    auto p = out.find("New balance: ");
    if (p != string::npos) {
        try {
            return stod(out.substr(p + 13));
        } catch (...) {}
    }
    p = out.find("Balance: ");
       if(p != string::npos) {
           try {
            return stod(out.substr(p + 9));
           }catch (...) {}
    }
    return 0.0;
}

static string parseAccountNumber(const string& out) {
    auto p = out.find("Account Number: ");
    int offset = 16;
    if (p == string::npos) {
        p = out.find("Number: ");
        offset = 8;
    }
    if(p == string::npos) return "";
     string s = out.substr(p + offset);
      auto nl = s.find('\n');
       if (nl != string::npos) s = s.substr(0, nl);
    while (!s.empty() && (s.back() == '\r' || s.back() == ' ' || s.back() == '\n'))
        s.pop_back();
    return s;
}

static string parseOTP(const string& out) {
    auto p = out.find("OTP: ");
    if (p == string::npos) return "";
    string s = out.substr(p + 5);
      auto nl = s.find('\n');
          if(nl != string::npos) s = s.substr(0, nl);
         while (!s.empty() && (s.back() == '\r' || s.back() == ' '))
        s.pop_back();
             return s;
}

static int parseOTPExpiry(const string& out) {
    auto p = out.find("expires in ");
    if(p == string::npos) return 120;
    try{
        return stoi(out.substr(p + 11));
           } catch (...) {
                  return 120;
    }
}

static int parseRequestId(const string& out) {
    auto p = out.find("ID: ");
    if (p == string::npos) return -1;
    try {
        return stoi(out.substr(p + 4));
    } catch (...) {
        return -1;
    }
}

// -- Global shared state ----------------------
static vector<User>   g_users;
static vector<Account>  g_accounts;
static vector<Transaction>  g_transactions;
static vector<AccountRequest> g_requests;
static vector<OTP>     g_otps;
static vector<PayaRequest>   g_paya;
static int g_acc_seq = 0, g_txn_id = 1000, g_req_id = 2001, g_paya_id = 5001;
static UserService* g_svc = nullptr;

static void rebuildSvc() {
    delete g_svc;
    g_svc = new UserService(g_users, g_accounts, g_transactions, g_requests, g_otps, g_paya, g_acc_seq, g_txn_id, g_req_id, g_paya_id);
}

static void loadAll() {
    std::lock_guard<std::recursive_mutex> lock(g_server_mutex); // Lock protected loading
    g_users  = Storage::loadUsers();
    g_accounts  = Storage::loadAccounts();
    g_transactions = Storage::loadTransactions();
    g_requests  = Storage::loadRequests();
    g_otps  = Storage::loadOTPs();
    g_paya = Storage::loadPayaRequests();
    
    g_acc_seq = 0;
    for (const auto& a : g_accounts) {
        if (a.number.size() >= 4) {
            try {
                int s = stoi(a.number.substr(a.number.size() - 4));
                if (s > g_acc_seq) g_acc_seq = s;
            } catch (...) {}
        }
    }
    
    g_txn_id = 1000;
    for(const auto& t : g_transactions)
        if (t.id > g_txn_id) g_txn_id = t.id;
        
    for(const auto& r : g_requests)
        if (r.id >= g_req_id) g_req_id = r.id + 1;
        
    for(const auto& p : g_paya)
        if (p.id >= g_paya_id) g_paya_id = p.id + 1;
        
    rebuildSvc();
}

int main() {
    srand((unsigned)time(nullptr));
    cout << fixed << setprecision(2);
    loadAll();

    httplib::Server svr;

    // -- GET /ping --------------------------
    svr.Get("/ping", [](const httplib::Request&, httplib::Response& res) {
        res.set_content(ok("pong"), "application/json");
    });

    // -- POST /auth/signup --------------------------------------
    svr.Post("/auth/signup", [](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        loadAll(); // load freshest data from disk to stay in sync with admin
        g_svc->logout(); // Clean any existing login state before signup
        json body;
        if (!parseBody(req, res, body)) return;
        if (!body.contains("national_code") || !body.contains("password")) {
            res.status = 400;
            res.set_content(err(400, "INVALID_REQUEST", "Error: Missing national_code or password."), "application/json");
            return;
        }
        
        Cap cap;
        g_svc->signup(body["national_code"], body["password"]);
        string out = cap.get();
        g_svc->logout(); // Force logout after signup to leave C++ session clean
        
        if (out.find("Error") != string::npos) {
            auto pair = mapErr(out);
            res.status = pair.first;
            res.set_content(err(pair.first, pair.second, out), "application/json");
        } else {
            res.set_content(ok("Signup successful."), "application/json");
        }
        });

    // -- POST /auth/login ---------------------------------------
    svr.Post("/auth/login", [](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        loadAll(); // load freshest data from disk to stay in sync with admin
        g_svc->logout(); // Clean any existing login state before login
        json body;
        if (!parseBody(req, res, body)) return;
        if (!body.contains("national_code") || !body.contains("password")) {
            res.status = 400;
            res.set_content(err(400, "INVALID_REQUEST", "Error: Missing national_code or password."), "application/json");
            return;
        }
        
        Cap cap;
        g_svc->login(body["national_code"], body["password"]);
        string out = cap.get();
        g_svc->logout();
        
        if (out.find("Error") != string::npos) {
            auto pair = mapErr(out);
            res.status = pair.first;
            res.set_content(err(pair.first, pair.second, out), "application/json");
        } else {
            string token = createSession(body["national_code"]);
            res.set_content(ok("Login successful.", {{"token", token}}), "application/json");
        }
        });

    // -- POST /auth/logout ----------------------------------------------------─
    svr.Post("/auth/logout", [](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        loadAll(); // load freshest data from disk to stay in sync with admin
        g_svc->logout(); 
        string token = extractToken(req);
        if (token.empty() || validateSession(token).empty()) {
            res.status = 401;
                 res.set_content(err(401, "INVALID_TOKEN", "Error: Invalid or expired token."), "application/json");
            return;
        }
        
        destroySession(token);
        res.set_content(ok("Logged out successfully."), "application/json");
        });

    // -- GET /branches ---------------------------
    svr.Get("/branches", [](const httplib::Request&, httplib::Response& res){
        std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        loadAll(); // Stay in sync with admin server changes
        vector<Branch> branches = Storage::loadBranches();
        json data = json::array();
        for (const auto& b : branches) {
            data.push_back({{"id", b.id}, {"name", b.name}});
        }
        res.set_content(ok("Branches list.", data), "application/json");
    });

    // -- POST /accounts/requests ------------------------------------------
    svr.Post("/accounts/requests", [](const httplib::Request& req, httplib::Response& res){
        std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        loadAll(); // Stay in sync with admin server changes
        string nc = requireAuth(req, res);
          if (nc.empty()) return;
        
             json body;
          if (!parseBody(req, res, body)) return;
        if(!body.contains("branch_id")) {
            res.status = 400;
                  res.set_content(err(400, "INVALID_REQUEST", "Error: Missing branch_id."), "application/json");
                         return;
        }
        
        g_svc->loginDirect(nc);
        Cap cap;
        vector<Branch> branches = Storage::loadBranches();
        g_svc->requestAccount(body["branch_id"], branches);
        string out = cap.get();
        g_svc->logout();
        
        if (out.find("Error") != string::npos) {
            auto pair = mapErr(out);
            res.status = pair.first;
            res.set_content(err(pair.first, pair.second, out), "application/json");
        } else {
            int req_id = parseRequestId(out);
            res.set_content(ok("Account request submitted successfully.", {{"request_id", req_id}}), "application/json");
        }
    });

    // -- GET /accounts/requests ------------------------------------------------
    svr.Get("/accounts/requests", [](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        loadAll(); // Stay in sync with admin server changes
        string nc = requireAuth(req, res);
        if (nc.empty()) return;
        
        json data = json::array();
        for (const auto& r : g_requests) {
            if (r.national_code == nc) {
                data.push_back({
                    {"id", r.id},
                    {"branch_id", r.branch_id},
                    {"status", r.status},
                    {"date", r.date},
                    {"reason", r.reason}
                });
            }
        }
        res.set_content(ok("My account requests.", data), "application/json");
    });

    // -- DELETE /accounts/requests/{request_id} ------------------------------
    svr.Delete("/accounts/requests/:id", [](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        loadAll(); // Stay in sync with admin server changes
        string nc = requireAuth(req, res);
        if (nc.empty()) return;
        
        int rid = stoi(req.path_params.at("id"));
        g_svc->loginDirect(nc);
        Cap cap;
        g_svc->cancelRequest(rid);
        string out = cap.get();
        g_svc->logout();
        
        if (out.find("Error") != string::npos) {
            auto pair = mapErr(out);
            res.status = pair.first;
            res.set_content(err(pair.first, pair.second, out), "application/json");
        } else {
            res.set_content(ok("Request cancelled."), "application/json");
        }
    });

    // -- PATCH /accounts/requests/{request_id}/activation ----------------------
    svr.Patch("/accounts/requests/:id/activation", [](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        loadAll(); // Stay in sync with admin server changes
        string nc = requireAuth(req, res);
        if (nc.empty()) return;
        
        json body;
        if (!parseBody(req, res, body)) return;
        if (!body.contains("account_password")) {
            res.status = 400;
            res.set_content(err(400, "INVALID_REQUEST", "Error: Missing account_password."), "application/json");
            return;
        }
        
        int rid = stoi(req.path_params.at("id"));
        g_svc->loginDirect(nc);
        Cap cap;
        g_svc->activateAccount(rid, body["account_password"]);
        string out = cap.get();
        g_svc->logout();
        
        if (out.find("Error") != string::npos) {
            auto pair = mapErr(out);
            res.status = pair.first;
            res.set_content(err(pair.first, pair.second, out), "application/json");
        } else {
            string acc_num = parseAccountNumber(out);
            res.set_content(ok("Account activated successfully.", {{"account_number", acc_num}}), "application/json");
        }
    });

    // -- GET /accounts ----------------------------------------------------------
    svr.Get("/accounts", [](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        loadAll(); // Stay in sync with admin server changes
        string nc = requireAuth(req, res);
        if (nc.empty()) return;
        
        json data = json::array();
        for (const auto& a : g_accounts) {
            if (a.owner_national_code == nc && a.is_active) {
                data.push_back({
                    {"number", a.number},
                    {"branch_id", a.branch_id},
                    {"balance", a.balance},
                    {"iban", a.iban}
                });
            }
        }
        res.set_content(ok("My active accounts.", data), "application/json");
    });

    // -- POST /accounts/{account_number}/deposits ------------------------------
    svr.Post("/accounts/:num/deposits", [](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        loadAll(); // Stay in sync with admin server changes
        string num = req.path_params.at("num");
        
        json body;
        if (!parseBody(req, res, body)) return;
        if (!body.contains("amount")) {
            res.status = 400;
            res.set_content(err(400, "INVALID_REQUEST", "Error: Missing amount."), "application/json");
            return;
        }
        
        Cap cap;
        g_svc->depositTo(num, body["amount"]);
        string out = cap.get();
        
        if (out.find("Error") != string::npos) {
            auto pair = mapErr(out);
            res.status = pair.first;
            res.set_content(err(pair.first, pair.second, out), "application/json");
        } else {
            double bal = parseNewBalance(out);
            res.set_content(ok("Deposit successful.", {{"new_balance", bal}}), "application/json");
        }
    });

    // -- POST /accounts/{account_number}/withdrawals --------------------------─
    svr.Post("/accounts/:num/withdrawals", [](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        loadAll(); // Stay in sync with admin server changes
        string nc = requireAuth(req, res);
        if (nc.empty()) return;
        
        string num = req.path_params.at("num");
        json body;
        if (!parseBody(req, res, body)) return;
        if (!body.contains("amount") || !body.contains("account_password")) {
            res.status = 400;
            res.set_content(err(400, "INVALID_REQUEST", "Error: Missing amount or account_password."), "application/json");
            return;
        }
        
        g_svc->loginDirect(nc);
        Cap cap;
        g_svc->withdrawFrom(num, body["amount"], body["account_password"]);
        string out = cap.get();
        g_svc->logout();
        
        if (out.find("Error") != string::npos) {
            auto pair = mapErr(out);
            res.status = pair.first;
            res.set_content(err(pair.first, pair.second, out), "application/json");
        } else {
            double bal = parseNewBalance(out);
            res.set_content(ok("Withdrawal successful.", {{"new_balance", bal}}), "application/json");
        }
    });

    // -- POST /transfers/card-to-card ------------------------------------------
    svr.Post("/transfers/card-to-card", [](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        loadAll(); // Stay in sync with admin server changes
        string nc = requireAuth(req, res);
        if (nc.empty()) return;
        
        json body;
        if (!parseBody(req, res, body)) return;
        if (!body.contains("from_account") || !body.contains("to_account") || !body.contains("amount") || !body.contains("account_password")) {
            res.status = 400;
            res.set_content(err(400, "INVALID_REQUEST", "Error: Missing parameters."), "application/json");
            return;
        }
        
        g_svc->loginDirect(nc);
        Cap cap;
        g_svc->sendMoney(body["from_account"], body["to_account"], body["amount"], body["account_password"]);
        string out = cap.get();
        g_svc->logout();
        
        if (out.find("Error") != string::npos) {
            auto pair = mapErr(out);
            res.status = pair.first;
            res.set_content(err(pair.first, pair.second, out), "application/json");
        } else {
            int tid = parseTxnId(out);
            double bal = parseNewBalance(out);
            res.set_content(ok("Transfer successful.", {{"transaction_id", tid}, {"new_balance", bal}}), "application/json");
        }
    });

    // -- POST /accounts/{account_number}/balance-inquiries --------------------─
    svr.Post("/accounts/:num/balance-inquiries", [](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        loadAll(); // Stay in sync with admin server changes
        string nc = requireAuth(req, res);
        if (nc.empty()) return;
        
        string num = req.path_params.at("num");
        g_svc->loginDirect(nc);
        Cap cap;
        g_svc->balanceInquiry(num);
        string out = cap.get();
        g_svc->logout();
        
        if (out.find("Error") != string::npos) {
            auto pair = mapErr(out);
            res.status = pair.first;
            res.set_content(err(pair.first, pair.second, out), "application/json");
        } else {
            double bal = parseNewBalance(out);
            res.set_content(ok("Balance inquiry successful.", {{"balance", bal}}), "application/json");
        }
    });

    // -- POST /auth/otp --------------------------------------------------------
    svr.Post("/auth/otp", [](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        loadAll(); // Stay in sync with admin server changes
        string nc = requireAuth(req, res);
        if (nc.empty()) return;
        
        json body;
        if (!parseBody(req, res, body)) return;
        if (!body.contains("account_number")) {
            res.status = 400;
            res.set_content(err(400, "INVALID_REQUEST", "Error: Missing account_number."), "application/json");
            return;
        }
        
        g_svc->loginDirect(nc);
        Cap cap;
        g_svc->requestOTP(body["account_number"]);
        string out = cap.get();
        g_svc->logout();
        
        if (out.find("Error") != string::npos) {
            auto pair = mapErr(out);
            res.status = pair.first;
            res.set_content(err(pair.first, pair.second, out), "application/json");
        } else {
            string otp = parseOTP(out);
            int exp = parseOTPExpiry(out);
            res.set_content(ok("OTP generated.", {{"otp", otp}, {"expires_in", exp}}), "application/json");
        }
    });

    // -- POST /payments/online ------------------------------------------------─
    svr.Post("/payments/online", [](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        loadAll(); // Stay in sync with admin server changes
        string nc = requireAuth(req, res);
        if (nc.empty()) return;
        
        json body;
        if (!parseBody(req, res, body)) return;
        if (!body.contains("from_account") || !body.contains("to_account") || !body.contains("amount") || !body.contains("otp")) {
            res.status = 400;
            res.set_content(err(400, "INVALID_REQUEST", "Error: Missing parameters."), "application/json");
            return;
        }
        
        g_svc->loginDirect(nc);
        Cap cap;
        g_svc->onlinePayment(body["from_account"], body["to_account"], body["amount"], body["otp"]);
        string out = cap.get();
        g_svc->logout();
        
        if (out.find("Error") != string::npos) {
            auto pair = mapErr(out);
            res.status = pair.first;
            res.set_content(err(pair.first, pair.second, out), "application/json");
        } else {
            int tid = parseTxnId(out);
            double bal = parseNewBalance(out);
            res.set_content(ok("Payment successful.", {{"transaction_id", tid}, {"new_balance", bal}}), "application/json");
        }
    });

    // -- GET /accounts/{account_number}/iban ----------------------------------─
    svr.Get("/accounts/:num/iban", [](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        loadAll(); // Stay in sync with admin server changes
        string nc = requireAuth(req, res);
        if (nc.empty()) return;
        
        string num = req.path_params.at("num");
        g_svc->loginDirect(nc);
        Cap cap;
        g_svc->showIBAN(num);
        string out = cap.get();
        g_svc->logout();
        
        if (out.find("Error") != string::npos) {
            auto pair = mapErr(out);
            res.status = pair.first;
            res.set_content(err(pair.first, pair.second, out), "application/json");
        } else {
            string iban = out.substr(out.find("IBAN: ") + 6);
            while(!iban.empty() && (iban.back()=='\r' || iban.back()=='\n' || iban.back()==' '))
                iban.pop_back();
            res.set_content(ok("IBAN fetched successfully.", {{"iban", iban}}), "application/json");
        }
    });

    // -- POST /transfers/paya --------------------------------------------------
    svr.Post("/transfers/paya", [](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        loadAll(); // Stay in sync with admin server changes
        string nc = requireAuth(req, res);
        if (nc.empty()) return;
        
        json body;
        if (!parseBody(req, res, body)) return;
        if (!body.contains("from_account") || !body.contains("destination_iban") || !body.contains("amount") || !body.contains("account_password")) {
            res.status = 400;
            res.set_content(err(400, "INVALID_REQUEST", "Error: Missing parameters."), "application/json");
            return;
        }
        
        g_svc->loginDirect(nc);
        Cap cap;
        g_svc->payaTransfer(body["from_account"], body["destination_iban"], body["amount"], body["account_password"]);
        string out = cap.get();
        g_svc->logout();
        
        if (out.find("Error") != string::npos) {
            auto pair = mapErr(out);
            res.status = pair.first;
            res.set_content(err(pair.first, pair.second, out), "application/json");
        } else {
            res.set_content(ok("Paya transfer submitted successfully."), "application/json");
        }
    });

    // -- GET /users/me/rank ----------------------------------------------------
    svr.Get("/users/me/rank", [](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        loadAll(); // Stay in sync with admin server changes
        string nc = requireAuth(req, res);
        if (nc.empty()) return;
        
        g_svc->loginDirect(nc);
        Cap cap;
        g_svc->myRank();
        string out = cap.get();
        g_svc->logout();
        
        if (out.find("Error") != string::npos) {
            auto pair = mapErr(out);
            res.status = pair.first;
            res.set_content(err(pair.first, pair.second, out), "application/json");
        } else {
            // parse score, level, and rank
            int score = 0, rank = 0;
            string level = "Bronze";
            auto p1 = out.find("Score: ");
            if (p1 != string::npos) score = stoi(out.substr(p1+7));
            auto p2 = out.find("Level: ");
            if (p2 != string::npos) {
                level = out.substr(p2+7);
                level = level.substr(0, level.find('\n'));
            }
            auto p3 = out.find("Rank: ");
            if (p3 != string::npos) rank = stoi(out.substr(p3+6));
            
            res.set_content(ok("My ranking status.", {{"score", score}, {"level", level}, {"rank", rank}}), "application/json");
        }
    });

    // -- GET /accounts/{account_number}/statement ------------------------------
    svr.Get("/accounts/:num/statement", [](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        loadAll(); // Stay in sync with admin server changes
        string nc = requireAuth(req, res);
        if (nc.empty()) return;
        
        string num = req.path_params.at("num");
        string fmt = req.has_param("format") ? req.get_param_value("format") : "json";
        
        if (fmt != "json" && fmt != "csv") {
            res.status = 422;
            res.set_content(err(422, "UNSUPPORTED_FORMAT", "Error: Unsupported format."), "application/json");
            return;
        }
        
        g_svc->loginDirect(nc);
        Cap cap;
        g_svc->exportHistory(num);
        string out = cap.get();
        g_svc->logout();
        
        if (out.find("Error") != string::npos) {
            auto pair = mapErr(out);
            res.status = pair.first;
            res.set_content(err(pair.first, pair.second, out), "application/json");
        } else {
            if (fmt == "csv") {
                // Statement export writes a local file (e.g. statement_XXXX.csv)
                // We should read the content and return it as text/csv [API_CONTRACT Section 21]
                string filename = "statement_" + stripD(num) + ".csv";
                std::ifstream f(filename);
                if (f.is_open()) {
                    string content((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
                    f.close();
                    res.set_content(content, "text/csv");
                } else {
                    res.status = 404;
                    res.set_content(err(404, "STATEMENT_NOT_FOUND", "Error: CSV statement file could not be generated."), "application/json");
                }
            } else {
                // Return JSON-formatted transactions matching the account
                json txs = json::array();
                for (const auto& t : g_transactions) {
                    if (t.from_acc == num || t.to_acc == num) {
                        txs.push_back({
                            {"id", t.id},
                            {"type", t.type},
                            {"date", t.date},
                            {"from_acc", t.from_acc},
                            {"to_acc", t.to_acc},
                            {"amount", t.amount},
                            {"balance_after", t.balance_after}
                        });
                    }
                }
                res.set_content(ok("Transaction history.", txs), "application/json");
            }
        }
    });

    // -- DELETE /users/me ------------------------------------------------------
    svr.Delete("/users/me", [](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        loadAll(); // Stay in sync with admin server changes
        string nc = requireAuth(req, res);
        if (nc.empty()) return;
        
        json body;
        if (!parseBody(req, res, body)) return;
        if (!body.contains("password")) {
            res.status = 400;
            res.set_content(err(400, "INVALID_REQUEST", "Error: Missing password."), "application/json");
            return;
        }
        
        g_svc->loginDirect(nc);
        Cap cap;
        g_svc->deleteMyUser(body["password"]);
        string out = cap.get();
        g_svc->logout();
        
        if (out.find("Error") != string::npos) {
            auto pair = mapErr(out);
            res.status = pair.first;
            res.set_content(err(pair.first, pair.second, out), "application/json");
        } else {
            string token = extractToken(req);
            destroySession(token);
            res.set_content(ok("User deleted successfully."), "application/json");
        }
    });

    cout << "User Server listening concurrently on port " << USER_PORT << "..." << endl;
    svr.listen("127.0.0.1", USER_PORT);
    return 0;
}
