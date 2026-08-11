#ifndef USERSERVICE_H
#define USERSERVICE_H

#include<string>
#include<vector>
#include "../models/user.h"
#include "../models/account.h"
#include "../models/Transaction.h"
#include "../models/Feesettings.h"
#include "../models/branch.h"
#include "../storage/storage.h"
#include "../utils/Hash.h"
#include "../utils/Idgenerator.h"

using namespace std;

static const double LIMIT_ONLINE =  50000000.0;
static const double LIMIT_TRANSFER= 200000000.0;
static const double LIMIT_PAYA = 500000000.0;
 

class UserService{
private:
    FeeSettings fee_settings;     
    vector<User>& users;
    vector<Account>& accounts;
    vector<Transaction>& transactions;
    vector<AccountRequest>& requests; 
    vector<OTP>&    otps;
    vector<PayaRequest>&  paya_requests;
       
    int& next_account_seq;
    int& next_transaction_id;
    int& next_request_id;// Phase 3,starts at 2001
    int& next_paya_id;

    
 
    User* current_user=nullptr; 

    Account* findAccount(const string& account_number);
    User* findUser(const string& national_code);
     AccountRequest* findRequest(int request_id);
    OTP*  findOTP (const string& account_number);
    Account*  findByIBAN(const string& iban);

    bool isValidNationalCode(const string& code);
    void saveAll();

public:
   UserService(vector<User>&  users,vector<Account>&  accounts,vector<Transaction>&  transactions,vector<AccountRequest>& requests,vector<OTP>& otps,
   vector<PayaRequest>& paya_requests,int& next_account_seq,int& next_transaction_id,int& next_request_id,int& next_paya_id);
     
    void signup(const string& national_code, const string& password);
    void login(const string& national_code, const string& password);
    void logout();

   void listBranches(const vector<Branch>& branches);


    // accounts
     void requestAccount(int branch_id, const vector<Branch>& branches);
    void myRequests();
    void cancelRequest(int request_id);
    void activateAccount(int request_id, const string& account_password);
    
    void myAccounts();
    void myRank();
    void deleteMyAccount(const string& account_number, const string& account_password);

    // money
    void depositTo(const string& account_number, double amount);
    void withdrawFrom(const string& account_number, double amount, const string& account_password);
    void sendMoney(const string& from, const string& to, double amount, const string& account_password);
    void balanceInquiry(const string& account_number);

    void requestOTP(const string& account_number);
    void onlinePayment(const string& from, const string& to, double amount, const string& otp_code);
 
    
    void showIBAN(const string& account_number);
    void payaTransfer(const string& from_account,const string& destination_iban,double amount, const string& account_password);
    void exportHistory(const string& account_number);
    
    void deleteMyUser(const string& user_password);
    void loginDirect(const string& national_code);
};

#endif
