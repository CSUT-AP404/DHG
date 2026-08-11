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


using namespace std;
using json=nlohmann::json;


//  Config 
static const int USER_PORT          = 47002;
static const int SESSION_TIMEOUT_MIN = 15;


//  Session store
struct UserSession{ string national_code; time_t last_active; };
static unordered_map<string,UserSession> sessions;

static string generateToken(){
    static const string chars=
        "abcdefghijklmnopqrstuvwxyz"
        "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
        "0123456789";
    string token;
    for(int i=0;i<32;i++) token+=chars[rand()%chars.size()];
    return token;
}
static string createSession(const string& nc){
    // invalidate any existing session for this user
    for(auto it=sessions.begin();it!=sessions.end();){
        if(it->second.national_code==nc) it=sessions.erase(it);
        else ++it;
    }
    string token=generateToken();
    sessions[token]={nc,time(nullptr)};
    return token;
}
// Returns "" if missing/invalid/expired, else nc (and refreshes timeout)
static string validateSession(const string& token){
    auto it=sessions.find(token);
    if(it==sessions.end()) return "";
    if(time(nullptr)-it->second.last_active>SESSION_TIMEOUT_MIN*60){
        sessions.erase(it); return "";
    }
    it->second.last_active=time(nullptr);
    return it->second.national_code;
}
static void destroySession(const string& token){ sessions.erase(token); }

// ── JSON response helpers ─────────────────────────────────────────────────────
static string ok(const string& message,const json& data=nullptr){
    json r; r["ok"]=true; r["message"]=message; r["data"]=data; return r.dump();
}
static string err(int,const string& code,const string& message){
    json r; r["ok"]=false;
    r["error"]["code"]=code; r["error"]["message"]=message;
    return r.dump();
}
static string extractToken(const httplib::Request& req){
    if(!req.has_header("Authorization")) return "";
    string auth=req.get_header_value("Authorization");
    if(auth.rfind("Bearer ",0)!=0) return "";
    return auth.substr(7);
}
// requireAuth: sets 401 and returns "" on failure, else returns national_code
static string requireAuth(const httplib::Request& req,httplib::Response& res){
    string raw=extractToken(req);
    if(raw.empty()){
        res.status=401;
        res.set_content(err(401,"AUTH_REQUIRED","Error: Authentication required."),"application/json");
        return "";
    }
    string nc=validateSession(raw);
    if(nc.empty()){
        res.status=401;
        res.set_content(err(401,"SESSION_EXPIRED","Error: Session expired."),"application/json");
        return "";
    }
    return nc;
}
// parseBody: sets 400 on failure
static bool parseBody(const httplib::Request& req,httplib::Response& res,json& out){
    try{ out=json::parse(req.body); return true; }
    catch(...){
        res.status=400;
        res.set_content(err(400,"INVALID_REQUEST","Error: Invalid JSON body."),"application/json");
        return false;
    }
}

// ── stdout capture ────────────────────────────────────────────────────────────
struct Cap{
    ostringstream buf; streambuf* old;
    Cap(){ old=cout.rdbuf(buf.rdbuf()); }
    ~Cap(){ cout.rdbuf(old); }
    string get(){ return buf.str(); }
};

// strip dashes from account number
static string stripD(const string& s){ string r; for(char c:s) if(c!='-') r+=c; return r; }

// ── Error code mapper ─────────────────────────────────────────────────────────
static pair<int,string> mapErr(const string& out){
    if(out.find("User already exists")!=string::npos)          return {409,"USER_ALREADY_EXISTS"};
    if(out.find("User already logged")!=string::npos)          return {409,"USER_ALREADY_EXISTS"};
    if(out.find("Invalid national code")!=string::npos)        return {400,"INVALID_NATIONAL_CODE"};
    if(out.find("User not found")!=string::npos)               return {401,"INVALID_CREDENTIALS"};
    if(out.find("Wrong user password")!=string::npos)          return {422,"WRONG_USER_PASSWORD"};
    if(out.find("Wrong account password")!=string::npos)       return {422,"WRONG_ACCOUNT_PASSWORD"};
    if(out.find("Source account not found")!=string::npos)     return {404,"SOURCE_ACCOUNT_NOT_FOUND"};
    if(out.find("Destination account not found")!=string::npos)return {404,"DESTINATION_ACCOUNT_NOT_FOUND"};
    if(out.find("Account not found")!=string::npos)            return {404,"ACCOUNT_NOT_FOUND"};
    if(out.find("Branch not found")!=string::npos)             return {404,"BRANCH_NOT_FOUND"};
    if(out.find("Request not found")!=string::npos)            return {404,"REQUEST_NOT_FOUND"};
    if(out.find("does not belong")!=string::npos)              return {403,"ACCOUNT_ACCESS_DENIED"};
    if(out.find("belong to user")!=string::npos)               return {403,"ACCOUNT_ACCESS_DENIED"};
    if(out.find("Request does not belong")!=string::npos)      return {403,"REQUEST_ACCESS_DENIED"};
    if(out.find("Insufficient funds")!=string::npos)           return {422,"INSUFFICIENT_FUNDS"};
    if(out.find("balance is positive")!=string::npos)          return {422,"ACCOUNT_BALANCE_POSITIVE"};
    if(out.find("User has accounts")!=string::npos)            return {422,"USER_HAS_ACCOUNTS"};
    if(out.find("limit exceeded")!=string::npos)               return {422,"TRANSACTION_LIMIT_EXCEEDED"};
    if(out.find("OTP expired")!=string::npos)                  return {422,"OTP_EXPIRED"};
    if(out.find("Invalid OTP")!=string::npos)                  return {422,"INVALID_OTP"};
    if(out.find("Invalid destination IBAN")!=string::npos)     return {422,"INVALID_DESTINATION_IBAN"};
    if(out.find("not approved")!=string::npos)                 return {422,"REQUEST_NOT_APPROVED"};
    if(out.find("not cancellable")!=string::npos)              return {422,"REQUEST_NOT_CANCELLABLE"};
    if(out.find("not pending")!=string::npos)                  return {422,"REQUEST_NOT_PENDING"};
    if(out.find("already have")!=string::npos)                 return {409,"ACCOUNT_REQUEST_CONFLICT"};
    if(out.find("Amount must be positive")!=string::npos)      return {422,"AMOUNT_MUST_BE_POSITIVE"};
    if(out.find("No branches")!=string::npos)                  return {404,"BRANCH_NOT_FOUND"};
    return {400,"INVALID_REQUEST"};
}

// ── Output parsers ────────────────────────────────────────────────────────────
static int parseTxnId(const string& out){
    auto p=out.find("Transaction ID: ");
    if(p==string::npos) return -1;
    try{ return stoi(out.substr(p+16)); }catch(...){ return -1; }
}
static double parseNewBalance(const string& out){
    auto p=out.find("New balance: ");
    if(p==string::npos) return 0.0;
    try{ return stod(out.substr(p+13)); }catch(...){ return 0.0; }
}
static string parseAccountNumber(const string& out){
    auto p=out.find("Number: ");
    if(p==string::npos) return "";
    string s=out.substr(p+8);
    auto nl=s.find('\n'); if(nl!=string::npos) s=s.substr(0,nl);
    while(!s.empty()&&(s.back()=='\r'||s.back()==' '||s.back()=='\n')) s.pop_back();
    return s;
}
static string parseOTP(const string& out){
    auto p=out.find("OTP: ");
    if(p==string::npos) return "";
    string s=out.substr(p+5);
    auto nl=s.find('\n'); if(nl!=string::npos) s=s.substr(0,nl);
    while(!s.empty()&&(s.back()=='\r'||s.back()==' ')) s.pop_back();
    return s;
}
static int parseOTPExpiry(const string& out){
    auto p=out.find("expires in ");
    if(p==string::npos) return 120;
    try{ return stoi(out.substr(p+11)); }catch(...){ return 120; }
}
static int parseRequestId(const string& out){
    auto p=out.find("ID: ");
    if(p==string::npos) return -1;
    try{ return stoi(out.substr(p+4)); }catch(...){ return -1; }
}

// shared states 


static vector<User>        g_users;
static vector<Account>  g_accounts;
static vector<Transaction>  g_transactions;
static vector<AccountRequest> g_requests;
static vector<OTP>  g_otps;
static vector<PayaRequest>  g_paya;
static int g_acc_seq=0, g_txn_id=1000, g_req_id=2001, g_paya_id=5001;
static UserService* g_svc=nullptr;

static void rebuildSvc(){
    delete g_svc;
    g_svc=new UserService(g_users,g_accounts,g_transactions,g_requests,
                          g_otps,g_paya,g_acc_seq,g_txn_id,g_req_id,g_paya_id);
}
static void loadAll(){
    g_users   =Storage::loadUsers();
    g_accounts  =Storage::loadAccounts();
    g_transactions=Storage::loadTransactions();
    g_requests  =Storage::loadRequests();
    g_otps  =Storage::loadOTPs();
    g_paya  =Storage::loadPayaRequests();
    g_acc_seq=0;
    for(const auto& a:g_accounts){
        if(a.number.size()>=4){
            try{ int s=stoi(a.number.substr(a.number.size()-4));
                 if(s>g_acc_seq) g_acc_seq=s; }catch(...){}
        }
    }
    g_txn_id=1000;
    for(const auto& t:g_transactions) if(t.id>g_txn_id) g_txn_id=t.id;
    for(const auto& r:g_requests)if(r.id>=g_req_id) g_req_id=r.id+1;
    for(const auto& p:g_paya)if(p.id>=g_paya_id) g_paya_id=p.id+1;
    rebuildSvc();
}




int main(){
  srand((unsigned)time(nullptr));
    cout<<fixed<<setprecision(2);
    loadAll();

    httplib::Server svr;

    // ── 404 handler ───────────────────────────────────────────────────────────
    svr.set_error_handler([](const httplib::Request&,httplib::Response& res){
        if(res.status==404)
            res.set_content(err(404,"ENDPOINT_NOT_FOUND","Error: Endpoint not found."),
                            "application/json");
    });

    // ── GET /ping ─────────────────────────────────────────────────────────────
    svr.Get("/ping",[](const httplib::Request&,httplib::Response& res){
        json data; data["server"]="user";
        res.status=200;
        res.set_content(ok("pong",data),"application/json");
    });

    // ── POST /auth/signup ─────────────────────────────────────────────────────
    svr.Post("/auth/signup",[](const httplib::Request& req,httplib::Response& res){
        json body; if(!parseBody(req,res,body)) return;
        if(!body.contains("national_code")||!body.contains("password")||
           !body["national_code"].is_string()||!body["password"].is_string()){
            res.status=400;
            res.set_content(err(400,"INVALID_REQUEST","Error: Missing or invalid fields."),
                            "application/json"); return;
        }
        string nc=body["national_code"].get<string>();
        string pw=body["password"].get<string>();
        if(nc.empty()||pw.empty()){
            res.status=400;
            res.set_content(err(400,"INVALID_REQUEST","Error: Fields cannot be empty."),
                            "application/json"); return;
        }
        Cap cap; g_svc->signup(nc,pw); string out=cap.get();
        if(out.find("Error:")!=string::npos){
            auto[st,code]=mapErr(out);
            res.status=st;
            res.set_content(err(st,code,out),"application/json");
        }else{
            json data; data["national_code"]=nc;
            res.status=200;
            res.set_content(ok("User created.",data),"application/json");
        }
    });



     svr.Post("/auth/login",[](const httplib::Request& req,httplib::Response& res){
        json body; if(!parseBody(req,res,body)) return;
        if(!body.contains("national_code")||!body.contains("password")||
           !body["national_code"].is_string()||!body["password"].is_string()){
            res.status=400;
            res.set_content(err(400,"INVALID_REQUEST","Error: Missing or invalid fields."),
                            "application/json"); return;
        }
        string nc=body["national_code"].get<string>();
        string pw=body["password"].get<string>();
        Cap cap; g_svc->login(nc,pw); string out=cap.get();
        if(out.find("Error:")!=string::npos){
            res.status=401;
            res.set_content(err(401,"INVALID_CREDENTIALS","Error: Invalid credentials."),
                            "application/json");
        }else{
            g_svc->logout(); // reset internal CLI state; token manages session
            string token=createSession(nc);
            json data; data["token"]=token; data["token_type"]="Bearer";
            res.status=200;
            res.set_content(ok("Logged in.",data),"application/json");
        }
    });

    // ── DELETE /auth/session ──────────────────────────────────────────────────
    svr.Delete("/auth/session",[](const httplib::Request& req,httplib::Response& res){
        string nc=requireAuth(req,res); if(nc.empty()) return;
        destroySession(extractToken(req));
        res.status=200;
        res.set_content(ok("Logged out.",nullptr),"application/json");
    });

    // ── GET /branches ─────────────────────────────────────────────────────────
    // Public — no auth required
    svr.Get("/branches",[](const httplib::Request&,httplib::Response& res){
        vector<Branch> branches=Storage::loadBranches();
        json arr=json::array();
        for(const auto& b:branches){
            json item; item["branch_id"]=b.id; item["name"]=b.name;
            arr.push_back(item);
        }
        string msg=arr.empty()?"No branches available.":"Branches retrieved.";
        res.status=200;
        res.set_content(ok(msg,arr),"application/json");
    });

    // ── POST /accounts/requests ───────────────────────────────────────────────
    svr.Post("/accounts/requests",[](const httplib::Request& req,httplib::Response& res){
        string nc=requireAuth(req,res); if(nc.empty()) return;
        json body; if(!parseBody(req,res,body)) return;
        if(!body.contains("branch_id")||!body["branch_id"].is_number_integer()){
            res.status=400;
            res.set_content(err(400,"INVALID_REQUEST","Error: Missing or invalid branch_id."),
                            "application/json"); return;
        }
        int bid=body["branch_id"].get<int>();
        // reload branches so new ones from admin are visible
        vector<Branch> branches=Storage::loadBranches();
        int old_req_id=g_req_id;
        Cap cap;
        g_svc->loginDirect(nc);
        g_svc->requestAccount(bid,branches);
        string out=cap.get();
        g_svc->logout();
        if(out.find("Error:")!=string::npos){
            auto[st,code]=mapErr(out);
            res.status=st;
            res.set_content(err(st,code,out),"application/json");
        }else{
            json data;
            data["request_id"]=old_req_id;
            data["branch_id"]=bid;
            data["status"]="PENDING";
            res.status=200;
            res.set_content(ok("Request submitted.",data),"application/json");
        }
    });

     svr.Get("/accounts/requests",[](const httplib::Request& req,httplib::Response& res){
        string nc=requireAuth(req,res); if(nc.empty()) return;
        // reload so admin approvals/rejections are visible
        g_requests=Storage::loadRequests();
        rebuildSvc();
        json arr=json::array();
        for(const auto& r:g_requests){
            if(r.national_code!=nc) continue;
            json item;
            item["request_id"]=r.id;
            item["branch_id"]=r.branch_id;
            item["status"]=r.status;
            item["timestamp"]=r.date;
            item["reason"]=r.reason.empty()?json(nullptr):json(r.reason);
            arr.push_back(item);
        }
        string msg=arr.empty()?"No account requests.":"Account requests retrieved.";
        res.status=200;
        res.set_content(ok(msg,arr),"application/json");
    });

    // ── DELETE /accounts/requests/{request_id} ────────────────────────────────
    svr.Delete(R"(/accounts/requests/(\d+))",[](const httplib::Request& req,httplib::Response& res){
        string nc=requireAuth(req,res); if(nc.empty()) return;
        int rid=stoi(req.matches[1]);
        Cap cap;
        g_svc->loginDirect(nc);
        g_svc->cancelRequest(rid);
        string out=cap.get();
        g_svc->logout();
        if(out.find("Error:")!=string::npos){
            auto[st,code]=mapErr(out);
            res.status=st;
            res.set_content(err(st,code,out),"application/json");
        }else{
            json data; data["request_id"]=rid; data["status"]="CANCELLED";
            res.status=200;
            res.set_content(ok("Request cancelled.",data),"application/json");
        }
    });

    // ── PATCH /accounts/requests/{request_id}/activation ──────────────────────
    svr.Patch(R"(/accounts/requests/(\d+)/activation)",[](const httplib::Request& req,httplib::Response& res){
        string nc=requireAuth(req,res); if(nc.empty()) return;
        json body; if(!parseBody(req,res,body)) return;
        if(!body.contains("account_password")||!body["account_password"].is_string()){
            res.status=400;
            res.set_content(err(400,"INVALID_REQUEST","Error: Missing account_password."),
                            "application/json"); return;
        }
        int rid=stoi(req.matches[1]);
        string pw=body["account_password"].get<string>();
        // reload requests so admin-approved status is visible
        g_requests=Storage::loadRequests();
        rebuildSvc();
        Cap cap;
        g_svc->loginDirect(nc);
        g_svc->activateAccount(rid,pw);
        string out=cap.get();
        g_svc->logout();
        if(out.find("Error:")!=string::npos){
            auto[st,code]=mapErr(out);
            res.status=st;
            res.set_content(err(st,code,out),"application/json");
        }else{
            string accNum=parseAccountNumber(out);
            // find the newly created account for IBAN and branch info
            Account* found=nullptr;
            for(auto& a:g_accounts)
                if(a.number==accNum||stripD(a.number)==stripD(accNum)){found=&a;break;}
            json data;
            data["request_id"]=rid;
            data["account_number"]=accNum;
            data["branch_id"]=found?found->branch_id:0;
            data["iban"]=found?found->iban:"";
            data["balance"]=found?found->balance:0.0;
            data["status"]="ACTIVE";
            res.status=200;
            res.set_content(ok("Account activated.",data),"application/json");
        }
    });
     svr.Get("/accounts",[](const httplib::Request& req,httplib::Response& res){
        string nc=requireAuth(req,res); if(nc.empty()) return;
        json arr=json::array();
        for(const auto& a:g_accounts){
            if(a.owner_national_code!=nc) continue;
            json item;
            item["account_number"]=a.number;
            item["branch_id"]=a.branch_id;
            item["iban"]=a.iban;
            item["balance"]=a.balance;
            item["status"]=a.is_active?"ACTIVE":"CLOSED";
            arr.push_back(item);
        }
        string msg=arr.empty()?"No active accounts.":"Accounts retrieved.";
        res.status=200;
        res.set_content(ok(msg,arr),"application/json");
    });

    // ── DELETE /accounts/{account_number} ─────────────────────────────────────
    svr.Delete(R"(/accounts/([^/]+))",[](const httplib::Request& req,httplib::Response& res){
        string nc=requireAuth(req,res); if(nc.empty()) return;
        json body; if(!parseBody(req,res,body)) return;
        if(!body.contains("account_password")||!body["account_password"].is_string()){
            res.status=400;
            res.set_content(err(400,"INVALID_REQUEST","Error: Missing account_password."),
                            "application/json"); return;
        }
        string acc=stripD(req.matches[1]);
        string pw=body["account_password"].get<string>();
        Cap cap;
        g_svc->loginDirect(nc);
        g_svc->deleteMyAccount(acc,pw);
        string out=cap.get();
        g_svc->logout();
        if(out.find("Error:")!=string::npos){
            auto[st,code]=mapErr(out);
            res.status=st;
            res.set_content(err(st,code,out),"application/json");
        }else{
            json data; data["account_number"]=req.matches[1].str();
            res.status=200;
            res.set_content(ok("Account deleted.",data),"application/json");
        }
    });

    // ── POST /accounts/{account_number}/deposits ──────────────────────────────
    // Public — no auth required (Phase 2 rule)
    svr.Post(R"(/accounts/([^/]+)/deposits)",[](const httplib::Request& req,httplib::Response& res){
        json body; if(!parseBody(req,res,body)) return;
        if(!body.contains("amount")||!body["amount"].is_number()){
            res.status=400;
            res.set_content(err(400,"INVALID_REQUEST","Error: Missing or invalid amount."),
                            "application/json"); return;
        }
        string acc=stripD(req.matches[1]);
        double amt=body["amount"].get<double>();
        Cap cap; g_svc->depositTo(acc,amt); string out=cap.get();
        if(out.find("Error:")!=string::npos){
            auto[st,code]=mapErr(out);
            res.status=st;
            res.set_content(err(st,code,out),"application/json");
        }else{
            int tid=parseTxnId(out); double bal=parseNewBalance(out);
            json data; data["transaction_id"]=tid; data["amount"]=amt; data["new_balance"]=bal;
            res.status=200;
            res.set_content(ok("Deposit successful.",data),"application/json");
        }
    });

    // ── POST /accounts/{account_number}/withdrawals ───────────────────────────
    svr.Post(R"(/accounts/([^/]+)/withdrawals)",[](const httplib::Request& req,httplib::Response& res){
        string nc=requireAuth(req,res); if(nc.empty()) return;
        json body; if(!parseBody(req,res,body)) return;
        if(!body.contains("amount")||!body["amount"].is_number()||
           !body.contains("account_password")||!body["account_password"].is_string()){
            res.status=400;
            res.set_content(err(400,"INVALID_REQUEST","Error: Missing fields."),
                            "application/json"); return;
        }
        string acc=stripD(req.matches[1]);
        double amt=body["amount"].get<double>();
        string pw=body["account_password"].get<string>();
        Cap cap;
        g_svc->loginDirect(nc);
        g_svc->withdrawFrom(acc,amt,pw);
        string out=cap.get();
        g_svc->logout();
        if(out.find("Error:")!=string::npos){
            auto[st,code]=mapErr(out);
            res.status=st;
            res.set_content(err(st,code,out),"application/json");
        }else{
            int tid=parseTxnId(out); double bal=parseNewBalance(out);
            json data; data["transaction_id"]=tid; data["amount"]=amt; data["new_balance"]=bal;
            res.status=200;
            res.set_content(ok("Withdrawal successful.",data),"application/json");
        }
    });
  // ── POST /transfers/card-to-card ──────────────────────────────────────────
    svr.Post("/transfers/card-to-card",[](const httplib::Request& req,httplib::Response& res){
        string nc=requireAuth(req,res); if(nc.empty()) return;
        json body; if(!parseBody(req,res,body)) return;
        if(!body.contains("from_account")||!body.contains("to_account")||
           !body.contains("amount")||!body.contains("account_password")){
            res.status=400;
            res.set_content(err(400,"INVALID_REQUEST","Error: Missing fields."),
                            "application/json"); return;
        }
        string frm=stripD(body["from_account"].get<string>());
        string to =stripD(body["to_account"].get<string>());
        double amt=body["amount"].get<double>();
        string pw =body["account_password"].get<string>();
        Cap cap;
        g_svc->loginDirect(nc);
        g_svc->sendMoney(frm,to,amt,pw);
        string out=cap.get();
        g_svc->logout();
        if(out.find("Error:")!=string::npos){
            auto[st,code]=mapErr(out);
            res.status=st;
            res.set_content(err(st,code,out),"application/json");
        }else{
            int tid=parseTxnId(out);
            double bal=parseNewBalance(out);
            double fee=0.0;
            auto fp=out.find("Transfer fee: ");
            if(fp!=string::npos){ try{ fee=stod(out.substr(fp+14)); }catch(...){} }
            json data;
            data["transaction_id"]=tid; data["amount"]=amt;
            data["fee"]=fee; data["new_balance"]=bal;
            res.status=200;
            res.set_content(ok("Transfer successful.",data),"application/json");
        }
    });

    // ── POST /accounts/{account_number}/balance-inquiries ─────────────────────
    svr.Post(R"(/accounts/([^/]+)/balance-inquiries)",[](const httplib::Request& req,httplib::Response& res){
        string nc=requireAuth(req,res); if(nc.empty()) return;
        string acc=stripD(req.matches[1]);
        Cap cap;
        g_svc->loginDirect(nc);
        g_svc->balanceInquiry(acc);
        string out=cap.get();
        g_svc->logout();
        if(out.find("Error:")!=string::npos){
            auto[st,code]=mapErr(out);
            res.status=st;
            res.set_content(err(st,code,out),"application/json");
        }else{
            double fee=0.0,bal=0.0;
            auto fp=out.find("Balance inquiry fee: ");
            if(fp!=string::npos){ try{ fee=stod(out.substr(fp+21)); }catch(...){} }
            auto bp=out.find("Balance: ");
            if(bp!=string::npos){ try{ bal=stod(out.substr(bp+9)); }catch(...){} }
            json data; data["balance_inquiry_fee"]=fee; data["balance"]=bal;
            res.status=200;
            res.set_content(ok("Balance retrieved.",data),"application/json");
        }
    });

    // ── POST /auth/otp ────────────────────────────────────────────────────────
    svr.Post("/auth/otp",[](const httplib::Request& req,httplib::Response& res){
        string nc=requireAuth(req,res); if(nc.empty()) return;
        json body; if(!parseBody(req,res,body)) return;
        if(!body.contains("account_number")||!body["account_number"].is_string()){
            res.status=400;
            res.set_content(err(400,"INVALID_REQUEST","Error: Missing account_number."),
                            "application/json"); return;
        }
        string acc=stripD(body["account_number"].get<string>());
        Cap cap;
        g_svc->loginDirect(nc);
        g_svc->requestOTP(acc);
        string out=cap.get();
        g_svc->logout();
        if(out.find("Error:")!=string::npos){
            auto[st,code]=mapErr(out);
            res.status=st;
            res.set_content(err(st,code,out),"application/json");
        }else{
            string otp_code=parseOTP(out);
            int exp_sec=parseOTPExpiry(out);
            json data;
            data["account_number"]=body["account_number"].get<string>();
            data["otp"]=otp_code;
            data["expires_in_seconds"]=exp_sec;
            res.status=200;
            res.set_content(ok("OTP generated.",data),"application/json");
        }
    });

    // ── POST /payments/online ─────────────────────────────────────────────────
    svr.Post("/payments/online",[](const httplib::Request& req,httplib::Response& res){
        string nc=requireAuth(req,res); if(nc.empty()) return;
        json body; if(!parseBody(req,res,body)) return;
        if(!body.contains("from_account")||!body.contains("to_account")||
           !body.contains("amount")||!body.contains("otp")){
            res.status=400;
            res.set_content(err(400,"INVALID_REQUEST","Error: Missing fields."),
                            "application/json"); return;
        }
        string frm=stripD(body["from_account"].get<string>());
        string to =stripD(body["to_account"].get<string>());
        double amt=body["amount"].get<double>();
        string otp=body["otp"].get<string>();
        Cap cap;
        g_svc->loginDirect(nc);
        g_svc->onlinePayment(frm,to,amt,otp);
        string out=cap.get();
        g_svc->logout();
        if(out.find("Error:")!=string::npos){
            auto[st,code]=mapErr(out);
            res.status=st;
            res.set_content(err(st,code,out),"application/json");
        }else{
            int tid=parseTxnId(out); double bal=parseNewBalance(out);
            json data; data["transaction_id"]=tid; data["amount"]=amt; data["new_balance"]=bal;
            res.status=200;
            res.set_content(ok("Payment successful.",data),"application/json");
        }
    });

      // ── GET /accounts/{account_number}/iban ───────────────────────────────────
    svr.Get(R"(/accounts/([^/]+)/iban)",[](const httplib::Request& req,httplib::Response& res){
        string nc=requireAuth(req,res); if(nc.empty()) return;
        string acc=stripD(req.matches[1]);
        // find account directly (no stdout needed)
        Account* found=nullptr;
        for(auto& a:g_accounts) if(stripD(a.number)==acc){found=&a;break;}
        if(!found){
            res.status=404;
            res.set_content(err(404,"ACCOUNT_NOT_FOUND","Error: Account not found."),
                            "application/json"); return;
        }
        if(found->owner_national_code!=nc){
            res.status=403;
            res.set_content(err(403,"ACCOUNT_ACCESS_DENIED","Error: Account does not belong to user."),
                            "application/json"); return;
        }
        json data; data["account_number"]=found->number; data["iban"]=found->iban;
        res.status=200;
        res.set_content(ok("IBAN retrieved.",data),"application/json");
    });

    // ── POST /transfers/paya ──────────────────────────────────────────────────
    svr.Post("/transfers/paya",[](const httplib::Request& req,httplib::Response& res){
        string nc=requireAuth(req,res); if(nc.empty()) return;
        json body; if(!parseBody(req,res,body)) return;
        if(!body.contains("from_account")||!body.contains("destination_iban")||
           !body.contains("amount")||!body.contains("account_password")){
            res.status=400;
            res.set_content(err(400,"INVALID_REQUEST","Error: Missing fields."),
                            "application/json"); return;
        }
        string frm =stripD(body["from_account"].get<string>());
        string iban=body["destination_iban"].get<string>();
        double amt =body["amount"].get<double>();
        string pw  =body["account_password"].get<string>();
        int old_paya_id=g_paya_id;
        Cap cap;
        g_svc->loginDirect(nc);
        g_svc->payaTransfer(frm,iban,amt,pw);
        string out=cap.get();
        g_svc->logout();
        if(out.find("Error:")!=string::npos){
            auto[st,code]=mapErr(out);
            res.status=st;
            res.set_content(err(st,code,out),"application/json");
        }else{
            json data; data["paya_id"]=old_paya_id; data["status"]="PENDING"; data["amount"]=amt;
            res.status=200;
            res.set_content(ok("Paya request registered.",data),"application/json");
        }
    });

    // ── GET /users/me/rank ────────────────────────────────────────────────────
    svr.Get("/users/me/rank",[](const httplib::Request& req,httplib::Response& res){
        string nc=requireAuth(req,res); if(nc.empty()) return;
        Cap cap;
        g_svc->loginDirect(nc);
        g_svc->myRank();
        string out=cap.get();
        g_svc->logout();
        // parse rank, score, level
        int rank=0,score=0; string level;
        auto rp=out.find("Rank : "); if(rp!=string::npos){ try{ rank=stoi(out.substr(rp+7)); }catch(...){} }
        auto sp=out.find("Score: "); if(sp!=string::npos){ try{ score=stoi(out.substr(sp+7)); }catch(...){} }
        auto lp=out.find("Level: ");
        if(lp!=string::npos){
            level=out.substr(lp+7);
            auto nl=level.find('\n'); if(nl!=string::npos) level=level.substr(0,nl);
            while(!level.empty()&&(level.back()=='\r'||level.back()==' ')) level.pop_back();
        }
        json data; data["rank"]=rank; data["score"]=score; data["level"]=level;
        res.status=200;
        res.set_content(ok("Rank retrieved.",data),"application/json");
    });
 // ── GET /accounts/{account_number}/statement ──────────────────────────────
    
    svr.Get(R"(/accounts/([^/]+)/statement)",[](const httplib::Request& req,httplib::Response& res){
        string nc=requireAuth(req,res); if(nc.empty()) return;
        string acc=stripD(req.matches[1]);
        string fmt="json";
        if(req.has_param("format")) fmt=req.get_param_value("format");

        // validate account & ownership
        Account* found=nullptr;
        for(auto& a:g_accounts) if(stripD(a.number)==acc){found=&a;break;}
        if(!found){
            res.status=404;
            res.set_content(err(404,"ACCOUNT_NOT_FOUND","Error: Account not found."),
                            "application/json"); return;
        }
        if(found->owner_national_code!=nc){
            res.status=403;
            res.set_content(err(403,"ACCOUNT_ACCESS_DENIED","Error: Account does not belong to user."),
                            "application/json"); return;
        }
        if(fmt!="json"&&fmt!="csv"){
            res.status=422;
            res.set_content(err(422,"UNSUPPORTED_FORMAT","Error: Unsupported format."),
                            "application/json"); return;
        }

        // collect transactions
        vector<Transaction> txns;
        for(const auto& t:g_transactions)
            if(stripD(t.from_acc)==acc||stripD(t.to_acc)==acc) txns.push_back(t);

        if(fmt=="json"){
            json arr=json::array();
            for(const auto& t:txns){
                json item;
                item["transaction_id"]=t.id; item["timestamp"]=t.date; item["type"]=t.type;
                item["amount"]=t.amount; item["balance_after"]=t.balance_after;
                item["from_account"]=t.from_acc.empty()?json(nullptr):json(t.from_acc);
                item["to_account"]  =t.to_acc.empty()  ?json(nullptr):json(t.to_acc);
                arr.push_back(item);
            }
            json data; data["account_number"]=found->number; data["transactions"]=arr;
            res.status=200;
            res.set_content(ok("Statement retrieved.",data),"application/json");
        }else{
            // CSV — sent through HTTP, client saves locally
            ostringstream csv;
            csv<<"id,timestamp,type,amount,balance_after,from,to\n";
            for(const auto& t:txns)
                csv<<t.id<<","<<t.date<<","<<t.type<<","
                   <<fixed<<setprecision(2)<<t.amount<<","
                   <<t.balance_after<<","<<t.from_acc<<","<<t.to_acc<<"\n";
            string fname="history_"+found->number+".csv";
            res.status=200;
            res.set_header("Content-Disposition","attachment; filename=\""+fname+"\"");
            res.set_content(csv.str(),"text/csv");
        }
    });
 // ── DELETE /users/me ──────────────────────────────────────────────────────
    svr.Delete("/users/me",[](const httplib::Request& req,httplib::Response& res){
        string nc=requireAuth(req,res); if(nc.empty()) return;
        json body; if(!parseBody(req,res,body)) return;
        if(!body.contains("password")||!body["password"].is_string()){
            res.status=400;
            res.set_content(err(400,"INVALID_REQUEST","Error: Missing password."),
                            "application/json"); return;
        }
        string pw=body["password"].get<string>();
        string token=extractToken(req);
        Cap cap;
        g_svc->loginDirect(nc);
        g_svc->deleteMyUser(pw);
        string out=cap.get();
        if(out.find("Error:")!=string::npos){
            g_svc->logout();
            auto[st,code]=mapErr(out);
            res.status=st;
            res.set_content(err(st,code,out),"application/json");
        }else{
            // session is already invalidated inside deleteMyUser (sets current_user=nullptr)
            destroySession(token);
            res.status=200;
            res.set_content(ok("User deleted.",nullptr),"application/json");
        }
    });

    cout<<"User server listening on 127.0.0.1:"<<USER_PORT<<"\n";
    svr.listen("127.0.0.1",USER_PORT);
    delete g_svc;
    return 0;
}
