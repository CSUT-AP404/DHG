#ifndef ADMINSERVICE_H
#define ADMINSERVICE_H

#include <string>
#include <vector>
#include "models/Feesettings.h"
#include "models/account.h"
#include "models/user.h"
#include "models/branch.h"
#include "models/Transaction.h"
#include "storage/storage.h"

using namespace std;

class AdminService{
private:
    FeeSettings fee_settings;
    vector<User>& users;
    vector<AccountRequest>& requests;
    vector<Account>&  accounts;
    vector<Branch>&   branches;
    vector<PayaRequest>&  paya_requests;
    vector<Transaction>&  transactions;
    int& next_transaction_id;
 
    AccountRequest* findRequest(int id);
    Branch*  findBranch(int id);
    PayaRequest* findPaya(int id);
    Account*  findByIBAN(const string& iban);
 
public:
   AdminService(vector<User>& users, vector<AccountRequest>& requests, vector<Account>& accounts,
vector<Branch>& branches, vector<PayaRequest>& paya_requests,
vector<Transaction>& transactions, int& next_transaction_id);

    void setTransferFee(double amount);
    void setBalanceInquiryFee(double amount);
    FeeSettings showFees() const;
    void showRankings() const;

    void branchDashboard(int branch_id);
    void listRequests(int branch_id);
    void approveRequest(int request_id);
    void rejectRequest(int request_id, const string&  reason);

    
    void listPayaRequests();
    void approvePaya(int paya_id);
    void rejectPaya(int paya_id);

};

#endif
