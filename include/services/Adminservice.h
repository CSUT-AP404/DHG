#ifndef ADMINSERVICE_H
#define ADMINSERVICE_H

#include<string>
#include<vector>
#include"models/user.h"
#include"models/account.h"
#include"models/Feesettings.h"
#include"storage/storage.h"

class AdminService{
private:
    Storage& storage;
    FeeSettings& fee_settings;
    std::vector<User>& users;
    std::vector<Account>& accounts;
    int& next_account_seq;

    User* findUser(const std::string& national_code);
    bool userHasAccounts(const std::string& national_code);

public:
    AdminService(Storage& storage, FeeSettings& fees,std::vector<User>& users, std::vector<Account>& accounts, int& next_account_seq);

    void createUser(const std::string& national_code, const std::string& password);
    void deleteUser(const std::string& national_code);
    std::string openAccount(const std::string& owner_national_code, int branch_id,  double initial_balance, const std::string& account_password);
    void setTransferFee(double amount);
    void setDepositFee(double amount);
    void setWithdrawFee(double amount);
    void setBalanceInquiryFee(double amount);
    FeeSettings showFees();
};

#endif
