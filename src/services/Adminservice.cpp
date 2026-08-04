#include"services/Adminservice.h"
#include<iostream>
#include<ctime>
#include<iomanip>
#include<algorithm>
 
using namespace std;
 
static string now_str() {
    time_t now = time(0); tm* t = localtime(&now);
    char buf[20]; strftime(buf, 20, "%Y-%m-%d %H:%M:%S", t);
    return string(buf);
}
 static string today_str(){
    time_t now = time(0); 
    tm* t = localtime(&now);
    char buf[11]; 
    strftime(buf, 11, "%Y-%m-%d", t);
    return string(buf);
}
 
static string stripSpaces(const string& s){
    string r; for (char c : s) if (c != ' ') r += c; return r;
}
 

AdminService::AdminService(vector<User>& users, vector<AccountRequest>& requests,
    vector<Account>& accounts, vector<Branch>& branches,
    vector<PayaRequest>& paya_requests, vector<Transaction>& transactions,
    int& next_transaction_id)
    : users(users), requests(requests), accounts(accounts), branches(branches),
      paya_requests(paya_requests), transactions(transactions),
      next_transaction_id(next_transaction_id)
{
    fee_settings = Storage::loadFeeSettings();
}
 
AccountRequest* AdminService::findRequest(int id){
    for(auto& r:requests) if(r.id == id) return &r;
    return nullptr;
}
Branch* AdminService::findBranch(int id){
    for(auto& b:branches) if(b.id == id) return &b;
    return nullptr;
}

PayaRequest* AdminService::findPaya(int id){
    for(auto& p:paya_requests) if(p.id == id) return &p;
    return nullptr;
}
 
Account* AdminService::findByIBAN(const string& iban){
    string clean = stripSpaces(iban);
    for(auto& a:accounts)
        if(stripSpaces(a.iban) == clean) return &a;
    return nullptr;
}
 
void AdminService::setTransferFee(double amount){
    fee_settings.transfer_fee = amount;
    Storage::saveFeeSettings(fee_settings);
}

void AdminService::setBalanceInquiryFee(double amount){
    fee_settings.balance_inquiry_fee= amount;
    Storage::saveFeeSettings(fee_settings);
}
FeeSettings AdminService::showFees()const{
    return fee_settings;
}
void AdminService::showRankings() const {
    if(users.empty()) {
        cout << "No users available." << endl;
        return;
    }

    vector<User> rankings = users;

    stable_sort(rankings.begin(), rankings.end(),
        [](const User& first, const User& second) {
            return first.score > second.score;
        });

    for(size_t i = 0; i < rankings.size(); i++) {
        cout << i + 1
             << " | " << rankings[i].national_code
             << " | Score: " << rankings[i].score
             << " | Level: " << rankings[i].getLevel()
             << endl;
    }
}

//---------------------------
void AdminService::branchDashboard(int branch_id){
    Branch* b= findBranch(branch_id);
    if(!b){cout<< "Error: Branch not found." << endl; return; }
 
    int active = 0;
    int pending = 0;
    int rejected = 0;
    string today = today_str();
 
    for(const auto& a:accounts)
        if(a.branch_id == branch_id && a.is_active) active++;
 
    for(const auto& r:requests) {
        if(r.branch_id != branch_id) continue;
        if(r.status == "PENDING") pending++;
        if(r.status == "REJECTED" && r.date.size() >= 10 && r.date.substr(0,10) == today)
            rejected++;
    }
 
    cout<< "Branch: "           << b->name << endl;
    cout<< "Active accounts : " << active  << endl;
    cout<< "Pending requests: " << pending << endl;
    cout<< "Rejected (today): " << rejected << endl;
}
 

void AdminService::listRequests(int branch_id){
    Branch* b= findBranch(branch_id);
    if(!b){cout<< "Error: Branch not found." << endl; return; }
 
    bool found= false;
    for(const auto& r : requests){
        if(r.branch_id == branch_id && r.status == "PENDING") {
            cout<< r.id
                 << " | User: "   << r.national_code
                 << " | Branch: " << r.branch_id
                 << " | "         << r.date
                 << " | PENDING"  << endl;
            found = true;
        }
    }
    if(!found) cout<< "No pending requests for this branch." << endl;
}

void AdminService::approveRequest(int request_id){
    AccountRequest* r = findRequest(request_id);
    if(!r){cout<< "Error: Request not found."     << endl; return; }
    if(r->status != "PENDING"){ cout << "Error: Request is not pending." << endl; return; }
    r->status= "APPROVED";
    r->date= now_str();
    Storage::saveRequests(requests);
    cout<< "Request " << request_id << " approved. Waiting for user activation." << endl;
}
void AdminService::rejectRequest(int request_id, const string& reason){
    AccountRequest* r = findRequest(request_id);
    if(!r){ cout << "Error: Request not found."     << endl; return; }
    if(r->status != "PENDING") { cout << "Error: Request is not pending." << endl; return; }
    r->status= "REJECTED";
    r->reason= reason;
    r->date= now_str();
    Storage::saveRequests(requests);
    cout<< "Request " << request_id << " rejected." << endl;
}

void AdminService::listPayaRequests(){
    if(paya_requests.empty()){cout<< "No paya requests." << endl; return; }
    for(const auto& p:paya_requests){
        string display_status = p.status;
          if (p.status== "PENDING")   display_status = "Pending";
           else if(p.status== "COMPLETED") display_status = "Completed";
             else if(p.status== "REJECTED")  display_status = "Rejected";
 
        cout<< "Source Account: "<< p.from_account << endl;
        cout<< "Request ID: "<< p.id<< endl;
        cout<< "Destination IBAN: "<< p.destination_iban << endl;
        cout<< "Amount: " << fixed << setprecision(2) << p.amount << endl;
        cout<< "Status: " << display_status<< endl;
        cout<< endl;
    }
}
 
void AdminService::approvePaya(int paya_id){
    PayaRequest* p = findPaya(paya_id);
    if(!p){cout<< "Error: Request not found."      << endl; return; }
    if(p->status != "PENDING"){cout<< "Error: Request is not pending." << endl; return; }
    Account* dst = findByIBAN(p->destination_iban);  
if(!dst){cout<< "Error: Destination account not found." << endl; return; }
    
dst->balance += p->amount;
    next_transaction_id++;
    transactions.push_back(Transaction(next_transaction_id, "PAYA", p->from_account , p->destination_iban,
     p->amount, now_str(), dst->balance));
      p->status ="COMPLETED";
       p->transaction_id =next_transaction_id;
    Storage::saveAccounts(accounts);
    Storage::saveTransactions(transactions);
    Storage::savePayaRequests(paya_requests);
    cout<< "Paya approved. Transaction ID: " << next_transaction_id << endl;
}

void AdminService::rejectPaya(int paya_id){
    PayaRequest* p=findPaya(paya_id);
    if(!p){cout<< "Error: Request not found."      << endl; return; }
    if(p->status != "PENDING"){cout<< "Error: Request is not pending." << endl; return; }
    for(auto& a:accounts)
        if(a.number == p->from_account){a.balance += p->amount; break; }
     p->status="REJECTED";
      Storage::saveAccounts(accounts);
      Storage::savePayaRequests(paya_requests);
            cout<< "Paya rejected. Amount returned to source account." << endl;
}
