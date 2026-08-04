#include "services/Bankservice.h"
#include "models/account.h"
#include "models/branch.h"
#include "models/Transaction.h"
#include "storage/storage.h"
#include "utils/Hash.h"
#include "utils/Idgenerator.h"
#include "json.hpp"

#include <iostream>
#include <iomanip>
#include <ctime>

using namespace std;

static string get_current_time(){
    time_t now=time(0);
    tm*ltm=localtime(&now);
    char buffer[20];
    strftime(buffer,20,"%Y-%m-%d %H:%M:%S",ltm);
    return string(buffer);
}
 

BankService::BankService(){
    cout<<fixed<<setprecision(2);
    branches=Storage::loadBranches();
    accounts=Storage::loadAccounts();
    transactions=Storage::loadTransactions();

    next_branch_id=0;
    for(auto&b:branches)
        if(b.id>next_branch_id)
            next_branch_id=b.id;

    next_account_seq=0;
    for(auto&a:accounts){
        string num=a.number;
        if(num.size()>=4){
            int seq=stoi(num.substr(num.size()-4));
            if(seq>next_account_seq)
                next_account_seq=seq;
        }
    }

    next_transaction_id=1000;
    for(auto&t:transactions)
        if(t.id>next_transaction_id)
            next_transaction_id=t.id;
}
vector<Branch>& BankService::getBranches() {
    return branches;
}


vector<Account>& BankService::getAccounts() {
    return accounts;
}
vector<Transaction>& BankService::getTransactions(){
    return transactions;
}
int& BankService::getNextTransactionId() {
    return next_transaction_id;
}

void BankService::saveAll(){
    Storage::saveBranches(branches);
    Storage::saveAccounts(accounts);
    Storage::saveTransactions(transactions);
}

Branch*BankService::findBranch(int branch_id){
    for(auto&b:branches)
        if(b.id==branch_id)
            return &b;
    return nullptr;
}

Account*BankService::findAccount(const string&account_number){
    for(auto&a:accounts)
        if(a.number==account_number)
            return &a;
    return nullptr;
}

void BankService::create_branch(string name){
    next_branch_id=IdGenerator::generate_BranchId(next_branch_id);
    Branch b(next_branch_id,name);
    branches.push_back(b);
    cout<<"Branch created. ID: "<<next_branch_id<<endl;
    saveAll();
}

void BankService::list_branches(){
    for(auto&b:branches)
        cout<<b.id<<" | "<<b.name<<endl;
}

void BankService::create_account(int branch_id,string password){
    Branch* branch=findBranch(branch_id);
    if(branch == nullptr){
        cout<<"Error: Branch not found."<<endl;
        return;
    }

    next_account_seq=IdGenerator::generate_AccountSeq(next_account_seq);

    string accNum;
    do{
        accNum=IdGenerator::generate_AccountNumber(branch_id, next_account_seq);
    } 
    while(findAccount(accNum)!= nullptr);

    string hashedPass=Hash::generate_Password(password);

    Account acc(accNum,branch_id,hashedPass);
    accounts.push_back(acc);

    cout<<"Account created. Number: "<<accNum<<endl;
    saveAll();
}

void BankService::close_account(string account_number,string password){
    Account*acc=findAccount(account_number);
    if(acc==nullptr){
        cout<<"Error: Account not found."<<endl;
        return;
    }

    if(!Hash::isPasswordCorrect(password,acc->password_hash)){
        cout<<"Error: Wrong password."<<endl;
        return;
    }

    acc->is_active=false;
    cout<<"Account closed."<<endl;
    saveAll();
}

void BankService::delete_account(string account_number,string password){
    Account*acc=findAccount(account_number);
    if(acc==nullptr){
        cout<<"Error: Account not found."<<endl;
        return;
    }

    if(!Hash::isPasswordCorrect(password,acc->password_hash)){
        cout<<"Error: Wrong password."<<endl;
        return;
    }

    vector<Account>remainingAccounts;
    for(auto&a:accounts)
        if(a.number!=account_number)
            remainingAccounts.push_back(a);
    accounts=remainingAccounts;

    vector<Transaction>remainingTransactions;
    for(auto&t:transactions)
        if(t.from_acc!=account_number&&t.to_acc!=account_number)
            remainingTransactions.push_back(t);
    transactions=remainingTransactions;

    cout<<"Account deleted."<<endl;
    saveAll();
}

void BankService::list_accounts(){
    for(auto&a:accounts){
        cout<<a.number<<" | Branch: "<<a.branch_id<<" | Active: "<<(a.is_active?"Yes":"No")<<" | Balance: "<<a.balance<<endl;
    }
}

void BankService::deposit(string account_number,double amount){
    if(amount<=0){
        cout<<"Error: Amount must be positive."<<endl;
        return;
    }

    Account*acc=findAccount(account_number);
    if(acc==nullptr){
        cout<<"Error: Account not found."<<endl;
        return;
    }

    if(!acc->is_active){
        cout<<"Error: Account is inactive."<<endl;
        return;
    }

    acc->balance+=amount;

    next_transaction_id=IdGenerator::generate_TransactionId(next_transaction_id);
    Transaction t(next_transaction_id,"DEPOSIT","",account_number,amount,get_current_time(),acc->balance);
    transactions.push_back(t);

    cout<<"Transaction ID: "<<next_transaction_id<<endl;
    cout<<"New balance: "<<acc->balance<<endl;

    saveAll();
}

void BankService::withdraw(string account_number,double amount,string password){
    if(amount<=0){
        cout<<"Error: Amount must be positive."<<endl;
        return;
    }

    Account*acc=findAccount(account_number);
    if(acc==nullptr){
        cout<<"Error: Account not found."<<endl;
        return;
    }

    if(!acc->is_active){
        cout<<"Error: Account is inactive."<<endl;
        return;
    }

    if(!Hash::isPasswordCorrect(password,acc->password_hash)){
        cout<<"Error: Wrong password."<<endl;
        return;
    }

    if(amount>acc->balance){
        cout<<"Error: Insufficient funds."<<endl;
        return;
    }

    acc->balance-=amount;

    next_transaction_id=IdGenerator::generate_TransactionId(next_transaction_id);
    Transaction t(next_transaction_id,"WITHDRAWAL",account_number,"",amount,get_current_time(),acc->balance);
    transactions.push_back(t);

    cout<<"Transaction ID: "<<next_transaction_id<<endl;
    cout<<"New balance: "<<acc->balance<<endl;

    saveAll();
}

void BankService::transfer(string from,string to,double amount,string password){
    if(amount<=0){
        cout<<"Error: Amount must be positive."<<endl;
        return;
    }
    if(from==to){
    cout<<"Error: Cannot transfer to the same account."<<endl;
    return;
  }


    Account*fromAcc=findAccount(from);
    if(fromAcc==nullptr){
        cout<<"Error: Account not found."<<endl;
        return;
    }

    if(!fromAcc->is_active){
        cout<<"Error: Account is inactive."<<endl;
        return;
    }

    if(!Hash::isPasswordCorrect(password,fromAcc->password_hash)){
        cout<<"Error: Wrong password."<<endl;
        return;
    }

    Account*toAcc=findAccount(to);
    if(toAcc==nullptr){
        cout<<"Error: Destination account not found."<<endl;
        return;
    }

    if(!toAcc->is_active){
        cout<<"Error: Destination account is inactive."<<endl;
        return;
    }

    if(amount>fromAcc->balance){
        cout<<"Error: Insufficient funds."<<endl;
        return;
    }

    fromAcc->balance-=amount;
    toAcc->balance+=amount;

    next_transaction_id=IdGenerator::generate_TransactionId(next_transaction_id);
    Transaction t(next_transaction_id,"TRANSFER",from,to,amount,get_current_time(),fromAcc->balance);
    transactions.push_back(t);

    cout<<"Transaction ID: "<<next_transaction_id<<endl;
    cout<<"New balance: "<<fromAcc->balance<<endl;

    saveAll();
}

void BankService::get_balance(string account_number){
    Account*acc=findAccount(account_number);
    if(acc==nullptr){
        cout<<"Error: Account not found."<<endl;
        return;
    }

    cout<<"Balance: "<<acc->balance<<endl;
    cout<<"Active: "<<(acc->is_active?"Yes":"No")<<endl;
    cout<<"Branch: "<<acc->branch_id<<endl;
}

void BankService::get_history(string account_number){
    Account*acc=findAccount(account_number);
    if(acc==nullptr){
        cout<<"Error: Account not found."<<endl;
        return;
    }

    bool found=false;

    for(auto&t:transactions){
        if(t.from_acc==account_number||t.to_acc==account_number){
            cout<<t.id<<" | "<<t.date<<" | "<<t.type<<" | ";
            if(t.type=="DEPOSIT")cout<<"+";
            else if(t.type=="WITHDRAWAL")cout<<"-";
            else if(t.type=="TRANSFER")cout<<(t.from_acc==account_number?"-":"+");
            cout<<t.amount<<" | Balance: "<<t.balance_after<<endl;
            found=true;
        }
    }

    if(!found)
        cout<<"No transactions found."<<endl;
}

void BankService::get_transaction(int transaction_id){
    for(auto&t:transactions){
        if(t.id==transaction_id){
            cout<<"ID: "<<t.id<<endl;
            cout<<"Time: "<<t.date<<endl;
            cout<<"Type: "<<t.type<<endl;
            cout<<"From: "<<t.from_acc<<endl;
            cout<<"To: "<<t.to_acc<<endl;
            cout<<"Amount: "<<t.amount<<endl;
            cout<<"Balance after: "<<t.balance_after<<endl;
            return;
        }
    }

    cout<<"Error: Transaction not found."<<endl;
}

void BankService::clear_history(string account_number,string password){
    Account*acc=findAccount(account_number);
    if(acc==nullptr){
        cout<<"Error: Account not found."<<endl;
        return;
    }

    if(!Hash::isPasswordCorrect(password,acc->password_hash)){
        cout<<"Error: Wrong password."<<endl;
        return;
    }

    vector<Transaction>remaining;
    for(auto&t:transactions)
        if(t.from_acc!=account_number&&t.to_acc!=account_number)
            remaining.push_back(t);
    transactions=remaining;

    cout<<"History cleared for "<<account_number<<"."<<endl;
    saveAll();
}

void BankService::reset_all(){
    cout<<"Are you sure? This deletes everything. (yes/no): ";
    string answer;
    cin>>answer;

    if(answer=="yes"){
        branches.clear();
        accounts.clear();
        transactions.clear();
        next_branch_id=0;
        next_account_seq=0;
        next_transaction_id=1000;
        cout<<"All data cleared."<<endl;
        saveAll();
    }else{
        cout<<"Cancelled."<<endl;
    }
}
