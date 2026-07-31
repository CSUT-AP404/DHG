#ifndef USERSERVICE_H
#define USERSERVICE_H

#include<string>
#include<vector>
#include"models/user.h"
#include"models/account.h"
#include"models/Transaction.h"
#include"models/Feesettings.h"
#include"models/branch.h"
#include"storage/storage.h"
#include"utils/Hash.h"
#include"utils/Idgenerator.h"

class UserService{
private:
    FeeSettings fee_settings;     
    vector<User>& users;
    vector<Account>& accounts;
    vector<Transaction>& transactions;
    vector<AccountRequest>& requests;       
    int& next_account_seq;
    int& next_transaction_id;
    int& next_request_id;// Phase 3, starts at 2001
 
    User* current_user=nullptr; 

    Account* findAccount(const string& account_number);
    User* findUser(const string& national_code);
     AccountRequest* findRequest(int request_id);

    bool isValidNationalCode(const string& code);
    void saveAll();

public:
      UserService(vector<User>&  users,vector<Account>&  accounts,vector<Transaction>&  transactions,vector<AccountRequest>& requests, int& next_account_seq,int& next_transaction_id, int& next_request_id);
    
    void signup(const string& national_code, const string& password);
    void login(const string& national_code, const string& password);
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
