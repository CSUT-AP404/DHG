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

static std::recursive_mutex g_server_mutex; 
using json=nlohmann::json;

// ── Config ───────────────────────────────────────────────────────────────────
static const int USER_PORT          = 47002; 
static const int SESSION_TIMEOUT_MIN = 15;

// ── Session store ─────────────────────────────────────────────────────────────
struct UserSession { 
    string national_code; 
    time_t last_active; 
}; 
static unordered_map<string,UserSession> sessions;

static string generateToken() { 
    static const string chars = "abcdefghijklmnopqrstuvwxyz" 
                                "ABCDEFGHIJKLMNOPQRSTUVWXYZ" 
                                "0123456789"; 
    string token; 
    for(int i=0; i<32; i++) 
        token += chars[rand() % chars.size()]; 
    return token; 
} 

static string createSession(const string& nc) { 
    // invalidate any existing session for this user 
    for(auto it=sessions.begin(); it!=sessions.end();) { 
        if(it->second.national_code==nc) 
            it = sessions.erase(it); 
        else 
            ++it; 
    } 
    string token = generateToken(); 
    sessions[token] = {nc, time(nullptr)}; 
    return token; 
} 

// Returns "" if missing/invalid/expired, else nc (and refreshes timeout) 
static string validateSession(const string& token) { 
    auto it = sessions.find(token); 
    if(it == sessions.end()) 
        return ""; 
    if(time(nullptr) - it->second.last_active > SESSION_TIMEOUT_MIN * 60) { 
        sessions.erase(it); 
        return ""; 
    } 
    it->second.last_active = time(nullptr); 
    return it->second.national_code; 
} 

static void destroySession(const string& token) { 
    sessions.erase(token); 
}

// ── JSON response helpers ───────────────────────────────────────────────────── 
static string ok(const string& message, const json& data=nullptr) { 
    json r; 
    r["ok"] = true; 
    r["message"] = message; 
    r["data"] = data; 
    return r.dump(); 
} 

static string err(int, const string& code, const string& message) { 
    json r; 
    r["ok"] = false; 
    r["error"]["code"] = code; 
    r["error"]["message"] = message; 
    return r.dump(); 
} 

static string extractToken(const httplib::Request& req) { 
    if(!req.has_header("Authorization")) 
        return ""; 
    string auth = req.get_header_value("Authorization"); 
    if(auth.rfind("Bearer ",0) != 0) 
        return ""; 
    return auth.substr(7); 
} 

// requireAuth: sets 401 and returns "" on failure, else returns national_code 
static string requireAuth(const httplib::Request& req, httplib::Response& res) { 
    string raw = extractToken(req); 
    if(raw.empty()) { 
        res.status = 401; 
        res.set_content(err(401,"AUTH_REQUIRED","Error: Authentication required."),"application/json"); 
        return ""; 
    } 
    string nc = validateSession(raw); 
    if(nc.empty()) { 
        res.status = 401; 
        res.set_content(err(401,"SESSION_EXPIRED","Error: Session expired."),"application/json"); 
        return ""; 
    } 
    return nc; 
} 

// parseBody: sets 400 on failure 
static bool parseBody(const httplib::Request& req, httplib::Response& res, json& out) { 
    try { 
        out = json::parse(req.body); 
        return true; 
    } 
    catch(...) { 
        res.status = 400; 
        res.set_content(err(400,"INVALID_REQUEST","Error: Invalid JSON body."),"application/json"); 
        return false; 
    } 
}

// ── stdout capture ──────────────────────────────────────────────────────────── 
struct Cap { 
    ostringstream buf; 
    streambuf* old; 
    Cap() { 
        old = cout.rdbuf(buf.rdbuf()); 
    } 
    ~Cap() { 
        cout.rdbuf(old); 
    } 
    string get() { 
        return buf.str(); 
    } 
};

// strip dashes from account number 
static string stripD(const string& s) { 
    string r; 
    for(char c:s) 
        if(c != '-') 
            r += c; 
    return r; 
}

// ── Error code mapper ───────────────────────────────────────────────────────── 
static pair<int,string> mapErr(const string& out) { 
    if(out.find("User already exists") != string::npos)          return {409,"USER_ALREADY_EXISTS"}; 
    if(out.find("User already logged") != string::npos)          return {409,"USER_ALREADY_EXISTS"}; 
    if(out.find("Invalid national code") != string::npos)        return {400,"INVALID_NATIONAL_CODE"}; 
    if(out.find("User not found") != string::npos)               return {401,"INVALID_CREDENTIALS"}; 
    if(out.find("Wrong user password") != string::npos)          return {422,"WRONG_USER_PASSWORD"}; 
    if(out.find("Wrong account password") != string::npos)       return {422,"WRONG_ACCOUNT_PASSWORD"}; 
    if(out.find("Source account not found") != string::npos)     return {404,"SOURCE_ACCOUNT_NOT_FOUND"}; 
    if(out.find("Destination account not found") != string::npos)return {404,"DESTINATION_ACCOUNT_NOT_FOUND"}; 
    if(out.find("Account not found") != string::npos)            return {404,"ACCOUNT_NOT_FOUND"}; 
    if(out.find("Branch not found") != string::npos)             return {404,"BRANCH_NOT_FOUND"}; 
    if(out.find("Request not found") != string::npos)            return {404,"REQUEST_NOT_FOUND"}; 
    if(out.find("does not belong") != string::npos)              return {403,"ACCOUNT_ACCESS_DENIED"}; 
    if(out.find("belong to user") != string::npos)               return {403,"ACCOUNT_ACCESS_DENIED"}; 
    if(out.find("Request does not belong") != string::npos)      return {403,"REQUEST_ACCESS_DENIED"}; 
    if(out.find("Insufficient funds") != string::npos)           return {422,"INSUFFICIENT_FUNDS"}; 
    if(out.find("balance is positive") != string::npos)          return {422,"ACCOUNT_BALANCE_POSITIVE"}; 
    if(out.find("User has accounts") != string::npos)            return {422,"USER_HAS_ACCOUNTS"}; 
    if(out.find("limit exceeded") != string::npos)               return {422,"TRANSACTION_LIMIT_EXCEEDED"}; 
    if(out.find("OTP expired") != string::npos)                  return {422,"OTP_EXPIRED"}; 
    if(out.find("Invalid OTP") != string::npos)                  return {422,"INVALID_OTP"}; 
    if(out.find("Invalid destination IBAN") != string::npos)     return {422,"INVALID_DESTINATION_IBAN"}; 
    if(out.find("not approved") != string::npos)                 return {422,"REQUEST_NOT_APPROVED"}; 
    if(out.find("not cancellable") != string::npos)              return {422,"REQUEST_NOT_CANCELLABLE"}; 
    if(out.find("not pending") != string::npos)                  return {422,"REQUEST_NOT_PENDING"}; 
    if(out.find("already have") != string::npos)                 return {409,"ACCOUNT_REQUEST_CONFLICT"}; 
    if(out.find("Amount must be positive") != string::npos)      return {422,"AMOUNT_MUST_BE_POSITIVE"}; 
    if(out.find("No branches") != string::npos)                  return {404,"BRANCH_NOT_FOUND"}; 
    return {400,"INVALID_REQUEST"}; 
}

// ── Output parsers ──────────────────────────────────────────────────────────── 
static int parseTxnId(const string& out) { 
    auto p = out.find("Transaction ID: "); 
    if(p == string::npos) return -1; 
    try { 
        return stoi(out.substr(p+16)); 
    } catch(...) { 
        return -1; 
    } 
} 

static double parseNewBalance(const string& out) { 
    auto p = out.find("New balance: "); 
    if(p == string::npos) return 0.0; 
    try { 
        return stod(out.substr(p+13)); 
    } catch(...) { 
        return 0.0; 
    } 
} 

static string parseAccountNumber(const string& out) { 
    auto p = out.find("Number: "); 
    if(p == string::npos) return ""; 
    string s = out.substr(p+8); 
    auto nl = s.find('\n'); 
    if(nl != string::npos) s = s.substr(0,nl); 
    while(!s.empty() && (s.back() == '\r' || s.back() == ' ' || s.back() == '\n')) 
        s.pop_back(); 
    return s; 
} 

static string parseOTP(const string& out) { 
    auto p = out.find("OTP: "); 
    if(p == string::npos) return ""; 
    string s = out.substr(p+5); 
    auto nl = s.find('\n'); 
    if(nl != string::npos) s = s.substr(0,nl); 
    while(!s.empty() && (s.back() == '\r' || s.back() == ' ')) 
        s.pop_back(); 
    return s; 
} 

static int parseOTPExpiry(const string& out) { 
    auto p = out.find("expires in "); 
    if(p == string::npos) return 120; 
    try { 
        return stoi(out.substr(p+11)); 
    } catch(...) { 
        return 120; 
    } 
} 

static int parseRequestId(const string& out) { 
    auto p = out.find("ID: "); 
    if(p == string::npos) return -1; 
    try { 
        return stoi(out.substr(p+4)); 
    } catch(...) { 
        return -1; 
    } 
}

// ── Shared states ─────────────────────────────────────────────────────────────
static vector<User>           g_users; 
static vector<Account>        g_accounts; 
static vector<Transaction>    g_transactions; 
static vector<AccountRequest> g_requests; 
static vector<OTP>            g_otps; 
static vector<PayaRequest>    g_paya; 
static int g_acc_seq=0, g_txn_id=1000, g_req_id=2001, g_paya_id=5001; 
static UserService* g_svc=nullptr;

static void rebuildSvc() { 
    delete g_svc; 
    g_svc = new UserService(g_users, g_accounts, g_transactions, g_requests, g_otps, g_paya, g_acc_seq, g_txn_id, g_req_id, g_paya_id); 
} 

static void loadAll() { 
    g_users        = Storage::loadUsers(); 
    g_accounts     = Storage::loadAccounts(); 
    g_transactions = Storage::loadTransactions(); 
    g_requests     = Storage::loadRequests(); 
    g_otps         = Storage::loadOTPs(); 
    g_paya         = Storage::loadPayaRequests(); 
    g_acc_seq = 0; 
    for(const auto& a : g_accounts) { 
        if(a.number.size() >= 4) { 
            try { 
                int s = stoi(a.number.substr(a.number.size()-4)); 
                if(s > g_acc_seq) g_acc_seq = s; 
            } catch(...) {} 
        } 
    } 
    g_txn_id = 1000; 
    for(const auto& t : g_transactions) 
        if(t.id > g_txn_id) g_txn_id = t.id; 
    for(const auto& r : g_requests) 
        if(r.id >= g_req_id) g_req_id = r.id+1; 
    for(const auto& p : g_paya) 
        if(p.id >= g_paya_id) g_paya_id = p.id+1; 
    rebuildSvc(); 
}

// ── Main Entry ───────────────────────────────────────────────────────────────
int main() { 
    srand((unsigned)time(nullptr)); 
    cout << fixed << setprecision(2); 
    loadAll();

    httplib::Server svr; 
    // ۱. فعال‌سازی ترد‌پول برای پشتیبانی از همروندی کامل
    svr.new_task_queue = []() { return new httplib::ThreadPool(12); }; 

    //  POST /transfers/card-to-card 
    svr.Post("/transfers/card-to-card", [](const httplib::Request& req, httplib::Response& res) { 
        // ۲. اصلاح قفل بازگشتی با استاندارد تمپلت C++
        std::lock_guard<std::recursive_mutex> lock(g_server_mutex); 
        
        string nc = requireAuth(req, res); 
        if(nc.empty()) return; 
        json body; 
        if(!parseBody(req, res, body)) return; 
        if(!body.contains("from_account") || !body.contains("to_account") || 
           !body.contains("amount") || !body.contains("account_password")) { 
            res.status = 400; 
            res.set_content(err(400, "INVALID_REQUEST", "Error: Missing fields."), "application/json"); 
            return; 
        } 
        string frm = stripD(body["from_account"].get<string>()); 
        string to  = stripD(body["to_account"].get<string>()); 
        double amt = body["amount"].get<double>(); 
        string pw  = body["account_password"].get<string>(); 
        Cap cap; 
        g_svc->loginDirect(nc); 
        g_svc->sendMoney(frm, to, amt, pw); 
        string out = cap.get(); 
        g_svc->logout(); 
        
        if(out.find("Error:") != string::npos) { 
            auto[st, code] = mapErr(out); 
            res.status = st; 
            res.set_content(err(st, code, out), "application/json"); 
        } else { 
            int tid = parseTxnId(out); 
            double bal = parseNewBalance(out); 
            double fee = 0.0; 
            auto fp = out.find("Transfer fee: "); 
            if(fp != string::npos) { 
                try { 
                    fee = stod(out.substr(fp+14)); 
                } catch(...) {} 
            } 
            json data; 
            data["transaction_id"] = tid; 
            data["amount"] = amt; 
            data["fee"] = fee; 
            data["new_balance"] = bal; 
            res.status = 200; 
            res.set_content(ok("Transfer successful.", data), "application/json"); 
        } 
    });

    //  DELETE /users/me 
    svr.Delete("/users/me", [](const httplib::Request& req, httplib::Response& res) { 
        // ۳. اصلاح قفل بازگشتی با استاندارد تمپلت C++
        std::lock_guard<std::recursive_mutex> lock(g_server_mutex); 
        
        string nc = requireAuth(req, res); 
        if(nc.empty()) return; 
        json body; 
        if(!parseBody(req, res, body)) return; 
        if(!body.contains("password") || !body["password"].is_string()) { 
            res.status = 400; 
            res.set_content(err(400, "INVALID_REQUEST", "Error: Missing password."), "application/json"); 
            return; 
        } 
        string pw = body["password"].get<string>(); 
        string token = extractToken(req); 
        Cap cap; 
        g_svc->loginDirect(nc); 
        g_svc->deleteMyUser(pw); 
        string out = cap.get(); 
        
        if(out.find("Error:") != string::npos) { 
            g_svc->logout(); 
            auto[st, code] = mapErr(out); 
            res.status = st; 
            res.set_content(err(st, code, out), "application/json"); 
        } else { 
            // session is already invalidated inside deleteMyUser (sets current_user=nullptr) 
            destroySession(token); 
            res.status = 200; 
            res.set_content(ok("User deleted.", nullptr), "application/json"); 
        } 
    });

    svr.listen("127.0.0.1", USER_PORT);
}
