#ifndef BANKSERVICE_H
#define BANKSERVICE_H

#include <string>
#include <vector>

#include "../models/branch.h"
#include "../models/account.h"
#include "../models/Transaction.h"

using namespace std;

class BankService
{
private:
    vector<Branch> branches;
    vector<Account> accounts;
    vector<Transaction> transactions;

    int next_branch_id;
    int next_account_seq;
    int next_transaction_id;

    Branch* findBranch(int branch_id);
    Account* findAccount(const string& account_number);

    void saveAll();

public:
    BankService();
    vector<Branch>& getBranches();
    vector<Account>& getAccounts();
    vector<Transaction>& getTransactions();
    int& getNextTransactionId();

    void create_branch(string name);
    void list_branches();

    void create_account(int branch_id, string password);
    void close_account(string account_number, string password);
    void delete_account(string account_number, string password);
    void list_accounts();
    void deposit(string account_number, double amount);
    void withdraw(string account_number, double amount, string password);
    void transfer(string from, string to, double amount, string password);
    void get_balance(string account_number);
    void get_history(string account_number);
    void get_transaction(int transaction_id);
    void clear_history(string account_number, string password);
    void reset_all();
};

#endif
