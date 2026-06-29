#include "storage/storage.h"
#include "models/account.h"
#include "models/branch.h"
#include "models/Transaction.h"
#include "models/user.h"
#include "models/Feesettings.h"
#include "json.hpp"

#include <fstream>
#include <string>

using json=nlohmann::json;

const std::string ACCOUNTS_PATH= "data/accounts.json";
const std::string BRANCHES_PATH= "data/branches.json";
const std::string TRANSACTIONS_PATH="data/transactions.json";
const std::string USERS_PATH= "data/users.json";
const std::string FEES_PATH="data/fees.json";

void Storage::saveAccounts(const std::vector<Account>&accounts){
    json j=json::array();
    for(const auto&acc:accounts)j.push_back(acc.toJson());
    std::ofstream file(ACCOUNTS_PATH);
    if(!file.is_open())return;
    file<<j.dump(4);
    file.close();
   }

 std::vector<Account> Storage::loadAccounts(){
    std::vector<Account>accounts;
    std::ifstream file(ACCOUNTS_PATH);
    if(!file.is_open())return accounts;
    json j;
    file>>j;
    for(const auto&item:j)accounts.push_back(Account::fromJson(item));
    file.close();
    return accounts;
}

void Storage::saveBranches(const std::vector<Branch>&branches){
    json j=json::array();
    for(const auto&b:branches)j.push_back(b.toJson());
    std::ofstream file(BRANCHES_PATH);
    if(!file.is_open())return;
    file<<j.dump(4);
    file.close();
}

std::vector<Branch> Storage::loadBranches(){
    std::vector<Branch>branches;
    std::ifstream file(BRANCHES_PATH);
    if(!file.is_open())return branches;
    json j;
    file>>j;
    for(const auto&item:j)branches.push_back(Branch::fromJson(item));
    file.close();
    return branches;
}
void Storage::saveTransactions(const std::vector<Transaction>&transactions){
    json j=json::array();
    for(const auto&t:transactions)j.push_back(t.toJson());
    std::ofstream file(TRANSACTIONS_PATH);
    if(!file.is_open())return;
    file<<j.dump(4);
    file.close();
  }

std::vector<Transaction> Storage::loadTransactions(){
    std::vector<Transaction>transactions;
    std::ifstream file(TRANSACTIONS_PATH);
    if(!file.is_open())return transactions;
    json j;
    file>>j;
    for(const auto&item:j)transactions.push_back(Transaction::fromJson(item));
    file.close();
    return transactions;
}
void Storage::saveUsers(const std::vector<User>& users){
    json j=json::array();
    for(const auto& u:users)j.push_back(u.toJson());
    std::ofstream file(USERS_PATH);
    if(!file.is_open())return;
    file<<j.dump(4);
    file.close();
}

std::vector<User> Storage::loadUsers(){
    std::vector<User>users;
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