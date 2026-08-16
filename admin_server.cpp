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
#include"include/services/Adminservice.h"
#include"include/services/Bankservice.h"
#include"include/models/Feesettings.h"
#include"include/models/account.h"
#include"include/models/branch.h"
#include"include/models/Transaction.h"
#include"include/models/user.h"
#include"include/storage/storage.h"
#include"include/utils/Idgenerator.h"
#include"include/utils/Hash.h"


using namespace std;
using json= nlohmann::json;

static std::recursive_mutex g_server_mutex;


static const int    ADMIN_PORT  = 47001;
static const string ADMIN_USERNAME= "admin";
static const string ADMIN_PASSWORD= "admin1234";
static const int    SESSION_TIMEOUT_MIN = 15;

struct AdminSession{
    time_t last_active;
};
static unordered_map<string, AdminSession> sessions;

static string generateToken(){
    static const string chars= "abcdefghijklmnopqrstuvwxyz"
                                 "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
                                 "0123456789";
    string token;
    for(int i = 0; i < 32; i++)
        token += chars[rand() % chars.size()];
    return token;
}

static string createSession(){
    std::lock_guard<std::recursive_mutex> lock(g_server_mutex); // Lock protected
    string token = generateToken();
    sessions[token] = { time(nullptr) };
    return token;
         }
         static string validateSession(const string& token){
    std::lock_guard<std::recursive_mutex> lock(g_server_mutex); // Lock protected
    auto it = sessions.find(token);
    if(it == sessions.end())
        return "";
             if(time(nullptr) - it->second.last_active > SESSION_TIMEOUT_MIN * 60) {
        sessions.erase(it);
        return "";
    }
    it->second.last_active = time(nullptr);
    return token;
}

static void destroySession(const string& token){
    std::lock_guard<std::recursive_mutex> lock(g_server_mutex); // Lock protected
    sessions.erase(token);
          }

// ── JSON response helpers ───────────────────────────
static string ok(const string& message, const json& data = nullptr){
    json r;
    r["ok"]= true;
    r["message"]= message;
    r["data"]= data;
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

static bool requireAuth(const httplib::Request& req, httplib::Response& res){
    std::lock_guard<std::recursive_mutex> lock(g_server_mutex); // Lock protected session read
    string raw = extractToken(req);
    if(raw.empty()){
        res.status = 401;
        res.set_content(err(401, "AUTH_REQUIRED", "Error: Authentication required."), "application/json");
        return false;
    }
    if(validateSession(raw).empty()){
        res.status = 401;
        res.set_content(err(401, "SESSION_EXPIRED", "Error: Session expired."), "application/json");
        return false;
    }
    return true;
}

static bool parseBody(const httplib::Request& req, httplib::Response& res, json& out){
    try {
        out = json::parse(req.body);
        return true;
    }catch (...) {
        res.status = 400;
        res.set_content(err(400, "INVALID_REQUEST", "Error: Invalid JSON body."), "application/json");
        return false;
    }
}

// ── stdout capture ──────────────────────────────────────────────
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

// ── Shared data — loaded once, mutated in place ───────────────────────────────
static vector<User>    g_users;
static vector<Account> g_accounts;
static vector<Branch>    g_branches;
static vector<Transaction>   g_transactions;
static vector<AccountRequest> g_requests;
static vector<PayaRequest>  g_paya;
static int  g_next_tid = 1000;
static AdminService*  g_admin_svc = nullptr;

static void reloadAll(){
    std::lock_guard<std::recursive_mutex> lock(g_server_mutex); // Lock protected reloading
    g_users = Storage::loadUsers();
    g_accounts  = Storage::loadAccounts();
    g_branches  = Storage::loadBranches();
    g_transactions = Storage::loadTransactions();
    g_requests  = Storage::loadRequests();
    g_paya   = Storage::loadPayaRequests();
    
    g_next_tid = 1000;
    for(const auto& t : g_transactions)
        if(t.id > g_next_tid) g_next_tid = t.id;
        
    delete g_admin_svc;
    g_admin_svc = new AdminService(g_users, g_requests, g_accounts, g_branches, g_paya, g_transactions, g_next_tid);
}

int main(){
    srand((unsigned)time(nullptr));
    cout<< fixed << setprecision(2);
    reloadAll();

    httplib::Server svr;

    // ── GET /ping ─────────────────────────────────────────────────────────────
    svr.Get("/ping", [](const httplib::Request&, httplib::Response& res) {
        res.set_content(ok("pong"), "application/json");
    });

    // ── POST /admin/auth/login ────────────────────────────────────────────────
    svr.Post("/admin/auth/login", [](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        json body;
        if(!parseBody(req, res, body)) return;
          if(!body.contains("username") || !body.contains("password")){
            res.status = 400;
            res.set_content(err(400, "INVALID_REQUEST", "Error: Missing username or password."), "application/json");
            return;
            }
        
                    if(body["username"] == ADMIN_USERNAME && body["password"] == ADMIN_PASSWORD) {
            string token = createSession();
                res.set_content(ok("Admin login successful.", {{"token", token}}), "application/json");
        } else{
            res.status = 401;
               res.set_content(err(401, "INVALID_CREDENTIALS", "Error: Invalid admin credentials."), "application/json");
        }
    });

    // ── POST /admin/auth/logout ──────────────────────────────────
    svr.Post("/admin/auth/logout", [](const httplib::Request& req, httplib::Response& res){
        std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        string token = extractToken(req);
          if(token.empty() || validateSession(token).empty()){
            res.status = 401;
            res.set_content(err(401, "INVALID_TOKEN", "Error: Invalid token."), "application/json");
               return;
        }
        destroySession(token);
          res.set_content(ok("Admin logged out successfully."), "application/json");
                    });

    // ── POST /admin/branches ──────────────────────────────────────────────────
    svr.Post("/admin/branches", [](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        reloadAll(); // load freshest data
                 if(!requireAuth(req, res)) return;
        
        json body;
            if(!parseBody(req, res, body)) return;
        if(!body.contains("name")) {
            res.status = 400;
               res.set_content(err(400, "INVALID_REQUEST", "Error: Missing branch name."), "application/json");
            return;
        }
        
        // Use BankService helper for branch creation
        Cap cap;
        BankService bank_svc;
        bank_svc.create_branch(body["name"]);
        string out = cap.get();
        
        reloadAll();
        
        if (out.find("Error") != string::npos) {
            res.status = 400;
            res.set_content(err(400, "INVALID_REQUEST", out), "application/json");
        } else {
            res.set_content(ok("Branch created successfully."), "application/json");
        }
    });

    // ── GET /admin/branches ────────────────────────────────────────
    svr.Get("/admin/branches", [](const httplib::Request& req, httplib::Response& res){
        std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        reloadAll(); // load freshest data
        if (!requireAuth(req, res)) return;
        
        json data = json::array();
        for (const auto& b : g_branches) {
            data.push_back({{"id", b.id}, {"name", b.name}});
        }
        res.set_content(ok("Branches list.", data), "application/json");
    });

    // ── GET /admin/branches/{branch_id}/dashboard ───────────────────────
    svr.Get("/admin/branches/:id/dashboard", [](const httplib::Request& req, httplib::Response& res){
        std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        reloadAll(); // load freshest data
        if (!requireAuth(req, res)) return;
        
         int bid = stoi(req.path_params.at("id"));
          Cap cap;
         g_admin_svc->branchDashboard(bid);
                string out = cap.get();
        
          if(out.find("Error") != string::npos){
            res.status = 404;
            res.set_content(err(404, "BRANCH_NOT_FOUND", out), "application/json");
        }else {
            res.set_content(ok("Branch dashboard fetched.", {{"dashboard", out}}), "application/json");
             }
    });

    // ── GET /admin/accounts ───────────────────────────────────────────────────
    svr.Get("/admin/accounts", [](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        reloadAll(); // load freshest data
        if(!requireAuth(req, res)) return;
        
        json data = json::array();
        for(const auto& a : g_accounts) {
            data.push_back({
                {"number", a.number},
                {"owner_national_code", a.owner_national_code},
                {"branch_id", a.branch_id},
                {"balance", a.balance},
                {"is_active", a.is_active},
                {"iban", a.iban}
            });
        }
        res.set_content(ok("All system accounts.", data), "application/json");
    });

    // ── POST /admin/accounts ──────────────────────────────────────────────────
    svr.Post("/admin/accounts", [](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        reloadAll(); // load freshest data
        if (!requireAuth(req, res)) return;
        
        json body;
        if (!parseBody(req, res, body)) return;
        if (!body.contains("branch_id") || !body.contains("national_code") || !body.contains("account_password")) {
            res.status = 400;
            res.set_content(err(400, "INVALID_REQUEST", "Error: Missing parameters."), "application/json");
            return;
        }
        
        // Create account directly
        BankService bank_svc;
        Cap cap;
        bank_svc.create_account(body["branch_id"], body["account_password"]);
        string out = cap.get();
        
        reloadAll(); // refresh memory
        
        if(out.find("Error") != string::npos) {
            res.status = 400;
            res.set_content(err(400, "INVALID_REQUEST", out), "application/json");
        } else {
            res.set_content(ok("Account created directly successfully."), "application/json");
        }
    });

    // ── PATCH /admin/accounts/{account_number}/status ──────────────────────────
    svr.Patch("/admin/accounts/:num/status", [](const httplib::Request& req, httplib::Response& res){
        std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        reloadAll(); // load freshest data
          if(!requireAuth(req, res)) return;
        
        string num = req.path_params.at("num");
          json body;
        if (!parseBody(req, res, body)) return;
          if(!body.contains("status")) {
            res.status = 400;
              res.set_content(err(400, "INVALID_REQUEST", "Error: Missing status parameter."), "application/json");
             return;
        }
        
          string stat = body["status"];
        if(stat != "ACTIVE" && stat != "CLOSED") {
            res.status = 422;
                  res.set_content(err(422, "INVALID_ACCOUNT_STATUS", "Error: Invalid status. Must be ACTIVE or CLOSED."), "application/json");
            return;
        }
        
        // Lock and modify memory
        bool found = false;
        for(auto& a : g_accounts){
            if(a.number == num){
                a.is_active = (stat == "ACTIVE");
                found = true;
                break;
            }
        }
        
        if(!found) {
            res.status = 404;
              res.set_content(err(404, "ACCOUNT_NOT_FOUND", "Error: Account not found."), "application/json");
        }else{
            Storage::saveAccounts(g_accounts);
               res.set_content(ok("Account status updated to " + stat + "."), "application/json");
        }
    });

    // ── DELETE /admin/accounts/{account_number} ────────────────────────────────
    svr.Delete("/admin/accounts/:num", [](const httplib::Request& req, httplib::Response& res){
        std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        reloadAll(); // load freshest data
           if (!requireAuth(req, res)) return;
        
        string num = req.path_params.at("num");
        bool found = false;
        for(auto it = g_accounts.begin(); it != g_accounts.end(); ++it) {
            if(it->number == num) {
                g_accounts.erase(it);
                found = true;
                break;
            }
        }
        
        if(!found){
            res.status = 404;
             res.set_content(err(404, "ACCOUNT_NOT_FOUND", "Error: Account not found."), "application/json");
        } else{
            Storage::saveAccounts(g_accounts);
              res.set_content(ok("Account deleted successfully."), "application/json");
        }
    });

    // ── POST /admin/accounts/{account_number}/deposits ────────────────────────
    svr.Post("/admin/accounts/:num/deposits", [](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        reloadAll(); // load freshest data
        if (!requireAuth(req, res)) return;
        
        string num = req.path_params.at("num");
        json body;
          if(!parseBody(req, res, body)) return;
        if(!body.contains("amount")) {
            res.status = 400;
               res.set_content(err(400, "INVALID_REQUEST", "Error: Missing amount."), "application/json");
             return;
        }
        
        BankService bank_svc;
        Cap cap;
        bank_svc.deposit(num, body["amount"]);
        string out = cap.get();
        
        reloadAll();
        
        if(out.find("Error") != string::npos){
            res.status = 422;
            res.set_content(err(422, "AMOUNT_MUST_BE_POSITIVE", out), "application/json");
        } else {
            res.set_content(ok("Direct deposit completed successfully."), "application/json");
        }
    });

    // ── POST /admin/transfers/paya/{paya_id}/approve ──────────────────────────
    svr.Post("/admin/transfers/paya/:id/approve", [](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        reloadAll(); // load freshest data
        if (!requireAuth(req, res)) return;
        
        int pid = stoi(req.path_params.at("id"));
        Cap cap;
        g_admin_svc->approvePaya(pid);
        string out = cap.get();
        
        if(out.find("Error") != string::npos) {
            res.status = 422;
            res.set_content(err(422, "PAYA_REQUEST_NOT_PENDING", out), "application/json");
        }else{
            reloadAll(); // refresh
            res.set_content(ok("Paya transfer approved and completed."), "application/json");
        }
    });

    // ── POST /admin/transfers/paya/{paya_id}/reject ───────────────────────────
    svr.Post("/admin/transfers/paya/:id/reject", [](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        reloadAll(); // load freshest data
        if (!requireAuth(req, res)) return;
        
        int pid = stoi(req.path_params.at("id"));
        Cap cap;
        g_admin_svc->rejectPaya(pid);
        string out = cap.get();
        
        if(out.find("Error") != string::npos){
               res.status = 422;
                        res.set_content(err(422, "PAYA_REQUEST_NOT_PENDING", out), "application/json");
        } else{
            reloadAll(); // refresh
               res.set_content(ok("Paya transfer rejected. Balance returned to source account."), "application/json");
        }
    });

    // ── GET /admin/fees ───────────────────────────────────────────────────────
    svr.Get("/admin/fees", [](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        reloadAll(); // load freshest data
        if (!requireAuth(req, res)) return;
        
        FeeSettings fees = g_admin_svc->showFees();
        res.set_content(ok("Fees configuration.", {
            {"transfer_fee", fees.transfer_fee},
            {"balance_inquiry_fee", fees.balance_inquiry_fee}
        }), "application/json");
    });

    // ── PUT /admin/fees ───────────────────────────────────────────────────────
    svr.Put("/admin/fees", [](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        reloadAll(); // load freshest data
          if(!requireAuth(req, res)) return;
        
        json body;
        if(!parseBody(req, res, body)) return;
          if(!body.contains("transfer_fee") || !body.contains("balance_inquiry_fee")) {
            res.status = 400;
               res.set_content(err(400, "INVALID_REQUEST", "Error: Missing parameters."), "application/json");
              return;
        }
        
        g_admin_svc->setTransferFee(body["transfer_fee"]);
        g_admin_svc->setBalanceInquiryFee(body["balance_inquiry_fee"]);
        
        res.set_content(ok("Fees configuration updated."), "application/json");
    });

    
    // ── GET /admin/branches/{branch_id}/account-requests ──────────────────────
    svr.Get("/admin/branches/:id/account-requests", [](const httplib::Request& req, httplib::Response& res){
        std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        if (!requireAuth(req, res)) return;
        reloadAll(); // refresh memory
        
        int bid = stoi(req.path_params.at("id"));
        json data = json::array();
          for (const auto& r : g_requests){
            if (r.branch_id == bid && r.status == "PENDING"){
                data.push_back({
                    {"id", r.id},
                    {"national_code", r.national_code},
                    {"branch_id", r.branch_id},
                    {"status", r.status},
                    {"date", r.date},
                    {"reason", r.reason}
                });
            }
        }
        res.set_content(ok("Branch pending requests.", data), "application/json");
    });

    // ── POST /admin/account-requests/{request_id}/approve ─────────────────────
    svr.Post("/admin/account-requests/:id/approve", [](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        if (!requireAuth(req, res)) return;
        reloadAll(); // refresh memory
        
        int rid = stoi(req.path_params.at("id"));
        Cap cap;
        g_admin_svc->approveRequest(rid);
        string out = cap.get();
        
        if (out.find("Error") != string::npos) {
            res.status = 422;
            res.set_content(err(422, "REQUEST_NOT_PENDING", out), "application/json");
        } else {
            reloadAll(); // refresh to save changes
            res.set_content(ok("Account request approved successfully."), "application/json");
        }
    });

    // ── POST /admin/account-requests/{request_id}/reject ──────────────────────
    svr.Post("/admin/account-requests/:id/reject", [](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        if (!requireAuth(req, res)) return;
        reloadAll(); // refresh memory
        
        json body;
          if (!parseBody(req, res, body)) return;
        string reason = body.value("reason", "Rejected by administrator.");
        
          int rid = stoi(req.path_params.at("id"));
                  Cap cap;
        g_admin_svc->rejectRequest(rid, reason);
        string out = cap.get();
        
                   if(out.find("Error") != string::npos) {
            res.status = 422;
            res.set_content(err(422, "REQUEST_NOT_PENDING", out), "application/json");
           } else {
            reloadAll(); // refresh
            res.set_content(ok("Account request rejected successfully."), "application/json");
        }
    });

    // ── GET /admin/transfers/paya ─────────────────────────────────────────────
    svr.Get("/admin/transfers/paya", [](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        if (!requireAuth(req, res)) return;
        reloadAll(); // refresh memory
        
        json data = json::array();
        for (const auto& p : g_paya) {
            data.push_back({
                {"id", p.id},
                {"from_account", p.from_account},
                {"destination_iban", p.destination_iban},
                {"amount", p.amount},
                {"status", p.status},
                {"transaction_id", p.transaction_id}
            });
        }
        res.set_content(ok("Paya requests list.", data), "application/json");
    });

    // ── POST /admin/accounts/{account_number}/withdrawals ─────────────────────
    svr.Post("/admin/accounts/:num/withdrawals", [](const httplib::Request& req, httplib::Response& res){
        std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        if (!requireAuth(req, res)) return;
        reloadAll(); // refresh memory
        
        string num = req.path_params.at("num");
          json body;
          if(!parseBody(req, res, body)) return;
             if(!body.contains("amount")) {
             res.status = 400;
            res.set_content(err(400, "INVALID_REQUEST", "Error: Missing amount."), "application/json");
            return;
        }
        
        BankService bank_svc;
        Cap cap;
        bank_svc.withdraw(num, body["amount"], ""); // Admin-privileged withdrawal (empty password)
        string out = cap.get();
        
        if (out.find("Error") != string::npos) {
            res.status = 422;
               res.set_content(err(422, "INSUFFICIENT_FUNDS", out), "application/json");
        }else {
            reloadAll(); // refresh
               res.set_content(ok("Admin direct withdrawal successful."), "application/json");
        }
    });

    // ── POST /admin/transfers ─────────────────────────────────────────────────
    svr.Post("/admin/transfers", [](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        if(!requireAuth(req, res)) return;
           reloadAll(); // refresh memory
        
        json body;
        if(!parseBody(req, res, body)) return;
          if(!body.contains("from_account") || !body.contains("to_account") || !body.contains("amount")) {
               res.status = 400;
            res.set_content(err(400, "INVALID_REQUEST", "Error: Missing parameters."), "application/json");
            return;
        }
        
        BankService bank_svc;
        Cap cap;
        bank_svc.transfer(body["from_account"], body["to_account"], body["amount"], ""); // Admin transfer
        string out = cap.get();
        
        if (out.find("Error") != string::npos) {
            res.status = 422;
            res.set_content(err(422, "INSUFFICIENT_FUNDS", out), "application/json");
        } else {
            reloadAll(); // refresh
            res.set_content(ok("Admin direct transfer successful."), "application/json");
        }
    });

    // ── GET /admin/accounts/{account_number}/balance ──────────────────────────
    svr.Get("/admin/accounts/:num/balance", [](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        if (!requireAuth(req, res)) return;
        reloadAll(); // refresh memory
        
        string num = req.path_params.at("num");
        BankService bank_svc;
        Cap cap;
        bank_svc.get_balance(num);
        string out = cap.get();
        
        if (out.find("Error") != string::npos) {
            res.status = 404;
            res.set_content(err(404, "ACCOUNT_NOT_FOUND", out), "application/json");
        } else {
            // parse balance from output "Balance: XXX.XX"
            double bal = 0.0;
            auto p = out.find("Balance: ");
            if (p != string::npos) {
                try { bal = stod(out.substr(p + 9)); } catch (...) {}
            }
            res.set_content(ok("Account balance fetched.", {{"balance", bal}}), "application/json");
        }
    });

    // ── GET /admin/accounts/{account_number}/transactions ─────────────────────
    svr.Get("/admin/accounts/:num/transactions", [](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        if (!requireAuth(req, res)) return;
        reloadAll(); // refresh memory
        
        string num = req.path_params.at("num");
        json txs = json::array();
        bool found = false;
        for (const auto& a : g_accounts) {
            if (a.number == num) {
                found = true;
                break;
            }
        }
        
        if (!found) {
            res.status = 404;
            res.set_content(err(404, "ACCOUNT_NOT_FOUND", "Error: Account not found."), "application/json");
            return;
        }
        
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
        res.set_content(ok("Account transaction list.", txs), "application/json");
    });

    // ── GET /admin/rankings ───────────────────────────────────────────────────
    svr.Get("/admin/rankings", [](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        if (!requireAuth(req, res)) return;
           reloadAll(); // refresh memory
        
        vector<User> sorted_users = g_users;
        sort(sorted_users.begin(), sorted_users.end(), [](const User& a, const User& b) {
            if (a.score != b.score) {
                return a.score > b.score; // Higher score first
            }
            return a.national_code < b.national_code; // Tie-breaker by national code
        });
        
        json data = json::array();
        int rank = 1;
        for (const auto& u : sorted_users) {
            data.push_back({
                {"rank", rank++},
                {"national_code", u.national_code},
                {"score", u.score},
                {"level", u.getLevel()}
            });
        }
        res.set_content(ok("Admin user rankings.", data), "application/json");
    });

    // ── DELETE /admin/maintenance/clear-history ────────────────────────────────
    svr.Delete("/admin/maintenance/clear-history", [](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        if (!requireAuth(req, res)) return;
        
        g_transactions.clear();
        Storage::saveTransactions(g_transactions);
        
        reloadAll(); // refresh
        res.set_content(ok("Transaction history cleared."), "application/json");
    });

    // ── POST /admin/maintenance/reset ──────────────────────────────────────────
    svr.Post("/admin/maintenance/reset", [](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::recursive_mutex> lock(g_server_mutex);
        if (!requireAuth(req, res)) return;
        
        g_users.clear();
        g_accounts.clear();
        g_branches.clear();
        g_transactions.clear();
        g_requests.clear();
        g_paya.clear();
        
        Storage::saveUsers(g_users);
        Storage::saveAccounts(g_accounts);
        Storage::saveBranches(g_branches);
        Storage::saveTransactions(g_transactions);
        Storage::saveRequests(g_requests);
        Storage::savePayaRequests(g_paya);
        
        reloadAll(); // refresh
        res.set_content(ok("System database reset successfully."), "application/json");
    });

    cout << "Admin Server listening concurrently on port " << ADMIN_PORT << "..." << endl;
    svr.listen("127.0.0.1", ADMIN_PORT);
    return 0;
}
