#ifndef ADMINSERVICE_H
#define ADMINSERVICE_H

#include "../models/Feesettings.h"
#include "../storage/storage.h"

using namespace std;

class AdminService{
private:
    FeeSettings fee_settings;
   
    vector<AccountRequest>& requests;
    vector<Account>&  accounts;
    vector<Branch>&   branches;

    
    AccountRequest* findRequest(int request_id);
    Branch*   findBranch (int branch_id);
 

public:
    AdminService(vector<AccountRequest>& requests,vector<Account>&  accounts,vector<Branch>&  branches);
 

    void setTransferFee(double amount);
    void setBalanceInquiryFee(double amount);
    FeeSettings showFees() const;

    void branchDashboard(int branch_id);
    void listRequests(int branch_id);
    void approveRequest(int request_id);
    void rejectRequest(int request_id, const string&  reason);

};

#endif
