#ifndef USERSERVICE_H
#define USERSERVICE_H

#include<string>
#include<vector>
#include"models/user.h"

#include"models/account.h"
#include"models/Transaction.h"
#include"models/Feesettings.h"
#include"storage/storage.h"
#include"utils/Hash.h"
#include"utils/Idgenerator.h"

class UserService{
private:
    Storage& storage;
    FeeSettings& fee_settings;
    std::vector<Account>& accounts;
    std::vector<Transaction>& transactions;

    Account* findAccount(const std::string& account_number);
    bool verifyPassword(const std::string& account_number, const std::string& password);

public:
    UserService(Storage& storage, FeeSettings& fees,std::vector<Account>& accounts, std::vector<Transaction>& transactions);

    void deposit(const std::string& account_number,const std::string& password, double amount);
    void withdraw(const std::string& account_number,const std::string& password, double amount);
    void transfer(const std::string& from_account,const std::string& from_password, const std::string& to_account, double amount, int from_branch, int to_branch);
    double checkBalance(const std::string& account_number, const std::string& password);
    std::vector<Account> viewMyAccounts(const std::string& national_code);
    std::vector<Transaction> viewTransactions(const std::string& account_number, const std::string& password);
};

#endif
