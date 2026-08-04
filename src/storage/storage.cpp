#include"storage/storage.h"
#include"models/account.h"
#include"models/branch.h"
#include"models/Transaction.h"
#include"models/user.h"
#include"models/Feesettings.h"
#include"json.hpp"
#include"vector"

#include<fstream>
#include<string>

using namespace std;
using json=nlohmann::json;

const string ACCOUNTS_PATH= "data/accounts.json";
const string BRANCHES_PATH= "data/branches.json";
const string TRANSACTIONS_PATH="data/transactions.json";
const string USERS_PATH= "data/users.json";
const string FEES_PATH="data/fees.json";
const string REQUESTS_PATH="data/requests.json";
const string OTPS_PATH ="data/otps.json";
const string PAYA_PATH= "data/paya_requests.json";


void Storage::saveAccounts(const vector<Account>&accounts){
    json j=json::array();
    for(const auto&acc:accounts)j.push_back(acc.toJson());
    std::ofstream file(ACCOUNTS_PATH);
    if(!file.is_open())return;
    file<<j.dump(4);
    file.close();
   }

   vector<Account> Storage::loadAccounts(){
    vector<Account>accounts;
    std::ifstream file(ACCOUNTS_PATH);
    if(!file.is_open())return accounts;
    json j;
    file>>j;
    for(const auto&item:j)accounts.push_back(Account::fromJson(item));
    file.close();
    return accounts;
}

void Storage::saveBranches(const vector<Branch>&branches){
    json j=json::array();
    for(const auto&b:branches)j.push_back(b.toJson());
    std::ofstream file(BRANCHES_PATH);
    if(!file.is_open())return;
    file<<j.dump(4);
    file.close();
}

std::vector<Branch> Storage::loadBranches(){
    vector<Branch>branches;
    std::ifstream file(BRANCHES_PATH);
    if(!file.is_open())return branches;
    json j;
    file>>j;
    for(const auto&item:j)branches.push_back(Branch::fromJson(item));
    file.close();
    return branches;
   }
void Storage::saveTransactions(const vector<Transaction>&transactions){
    json j=json::array();
    for(const auto&t:transactions)j.push_back(t.toJson());
    std::ofstream file(TRANSACTIONS_PATH);
    if(!file.is_open())return;
    file<<j.dump(4);
    file.close();
  }

std::vector<Transaction> Storage::loadTransactions(){
    vector<Transaction>transactions;
    std::ifstream file(TRANSACTIONS_PATH);
    if(!file.is_open())return transactions;
    json j;
    file>>j;
    for(const auto&item:j)transactions.push_back(Transaction::fromJson(item));
    file.close();
    return transactions;
}
void Storage::saveUsers(const vector<User>& users){
    json j=json::array();
    for(const auto& u:users)j.push_back(u.toJson());
    std::ofstream file(USERS_PATH);
    if(!file.is_open())return;
    file<<j.dump(4);
    file.close();
}

std::vector<User> Storage::loadUsers(){
    vector<User>users;
    std::ifstream file(USERS_PATH);
    if(!file.is_open())return users;
    json j;
    file>>j;
    for(const auto&item:j)users.push_back(User::fromJson(item));
    file.close();
    return users;
}

void Storage::saveFeeSettings(const FeeSettings& fees){
    std::ofstream file(FEES_PATH);
    if(!file.is_open())return;
    file<<fees.toJson().dump(4);
    file.close();
}

FeeSettings Storage::loadFeeSettings(){
    std::ifstream file(FEES_PATH);
    if(!file.is_open())return FeeSettings::getDefault();
    json j;
    file>>j;
    file.close();
    return FeeSettings::fromJson(j);
}

void Storage::saveRequests(const vector<AccountRequest>& requests){
    json j =json::array();
    for(const auto& r:requests) j.push_back(r.toJson());
    std::ofstream f(REQUESTS_PATH);
    if(f.is_open()) f<<j.dump(4);
}
 
std::vector<AccountRequest> Storage::loadRequests(){
    vector<AccountRequest> v;
    std::ifstream f(REQUESTS_PATH);
    if(!f.is_open()) return v;
    json j; f>>j;
    for(const auto& item:j) v.push_back(AccountRequest::fromJson(item));
    return v;
}

void Storage::saveOTPs(const vector<OTP>& v){
    json j= json::array();
    for(const auto& o:v) j.push_back(o.toJson());
    std::ofstream f(OTPS_PATH);
    if(f.is_open()) f << j.dump(4);
}
    vector<OTP> Storage::loadOTPs(){
    vector<OTP> v;
    std::ifstream f(OTPS_PATH);
    if(!f.is_open()) return v;
    json j; f >> j;
    for(const auto& item : j) v.push_back(OTP::fromJson(item));
    return v;
}
 
void Storage::savePayaRequests(const vector<PayaRequest>& v){
    json j= json::array();
    for(const auto& p : v) j.push_back(p.toJson());
    std::ofstream f(PAYA_PATH);
    if(f.is_open()) f << j.dump(4);
}
vector<PayaRequest> Storage::loadPayaRequests(){
    vector<PayaRequest> v;
    std::ifstream f(PAYA_PATH);
    if(!f.is_open()) return v;
    json j; f >> j;
    for(const auto& item : j) v.push_back(PayaRequest::fromJson(item));
    return v;
}