#include "storage/storage.h"
#include "models/account.h"
#include "models/branch.h"
#include "models/Transaction.h"
#include "json.hpp"

#include <fstream>
#include <string>

using json=nlohmann::json;

const std::string ACCOUNTS_PATH= "data/accounts.json";
const std::string BRANCHES_PATH= "data/branches.json";
const std::string TRANSACTIONS_PATH="data/transactions.json";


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
