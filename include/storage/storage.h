#ifndef STORAGE_H
#define STORAGE_H

#include <vector>
#include "../models/account.h"
#include "../models/branch.h"
#include "../models/Transaction.h"
#include "../models/user.h"            
#include "../models/Feesettings.h"     

using namespace std;

class Storage{
public:
    static void saveAccounts(const vector<Account>& accounts);
    static vector<Account> loadAccounts();

    static void saveBranches(const vector<Branch>& branches);
    static vector<Branch> loadBranches();

    static void saveTransactions(const vector<Transaction>& transactions);
    static vector<Transaction> loadTransactions();

    static void saveUsers(const vector<User>& users);          
    static vector<User> loadUsers();  

    static void saveFeeSettings(const FeeSettings& fees);           
    static FeeSettings loadFeeSettings();
    
    static void saveRequests(const vector<AccountRequest>& requests);
    static vector<AccountRequest> loadRequests();

     static void saveOTPs(const vector<OTP>&  otps);
    static vector<OTP>   loadOTPs();

       static void savePayaRequests(const vector<PayaRequest>& payas);
    static vector<PayaRequest> loadPayaRequests();
};
 
 

#endif
