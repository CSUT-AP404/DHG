#ifndef STORAGE_H
#define STORAGE_H

#include <vector>
#include "../models/account.h"
#include "../models/branch.h"
#include "../models/Transaction.h"
#include "../models/user.h"            
#include "../models/Feesettings.h"     

class Storage{
public:
    static void saveAccounts(const std::vector<Account>& accounts);
    static std::vector<Account> loadAccounts();
    static void saveBranches(const std::vector<Branch>& branches);
    static std::vector<Branch> loadBranches();
    static void saveTransactions(const std::vector<Transaction>& transactions);
    static std::vector<Transaction> loadTransactions();

    static void saveUsers(const std::vector<User>& users);          
    static std::vector<User> loadUsers();                           
    static void saveFeeSettings(const FeeSettings& fees);           
    static FeeSettings loadFeeSettings();                           
};

#endif
