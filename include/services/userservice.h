#ifndef USERSERVICE_H
#define USERSERVICE_H

#include<string>
#include<vector>
#include"../models/user.h"
#include"../models/account.h"
#include"../models/Transaction.h"
#include"../models/Feesettings.h"
#include"../storage/storage.h"
#include"../utils/Hash.h"
#include"../utils/Idgenerator.h"

class UserService{
private:
    FeeSettings fee_settings;     
    std::vector<User>& users;
    std::vector<Account>& accounts;
    std::vector<Transaction>& transactions;
    int& next_account_seq;
    int& next_transaction_id;

    User* current_user=nullptr; 

    Account* findAccount(const std::string& account_number);
    User* findUser(const std::string& national_code);
    bool isValidNationalCode(const std::string& code);
    void saveAll();

public:
    UserService(std::vector<User>& users,
                std::vector<Account>& accounts, std::vector<Transaction>& transactions,
                int& next_account_seq, int& next_transaction_id);

    // session
    void signup(const std::string& national_code, const std::string& password);
    void login(const std::string& national_code, const std::string& password);
    void logout();

    // accounts
    void openAccount(const std::string& account_password);
    void myAccounts();
    void deleteMyAccount(const std::string& account_number, const std::string& account_password);

    // money
    void depositTo(const std::string& account_number, double amount);
    void withdrawFrom(const std::string& account_number, double amount, const std::string& account_password);
    void sendMoney(const std::string& from, const std::string& to, double amount, const std::string& account_password);
    void balanceInquiry(const std::string& account_number);

    void deleteMyUser(const std::string& user_password);
};

#endif
