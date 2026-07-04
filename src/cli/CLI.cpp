#include "cli/CLI.h"
#include "services/Bankservice.h"

#include <iostream>
#include <sstream>
#include <iomanip>

using namespace std;

static string readQuotedOrPlainString(stringstream& ss){
    ss>>ws;
    if(ss.peek()=='"'){
        string result;
        char c;
        ss.get(c);
        while(ss.get(c)&&c!='"'){
            result+=c;
        }
        return result;
    }
    string result;
    ss>>result;
    return result;
}

void CLI::run(){
    string line;
    while(getline(cin,line)){
        if(line==""){
            continue;
        }
        handle_command(line);
    }
}

void CLI::handle_command(string line){
    stringstream ss(line);
    string command;
    ss>>command;

    if(command=="create_branch"){
        string name=readQuotedOrPlainString(ss);
        bank.create_branch(name);
    }

    else if(command=="list_branches"){
        bank.list_branches();
        }

    else if(command=="create_account"){
        int branch_id;
        ss>>branch_id;
        cout<<"Enter password: ";
        string password;
        cin>>password;
        cin.ignore();

        bank.create_account(branch_id,password);
    }

    else if(command=="list_accounts"){
        bank.list_accounts();
    }

    else if(command=="close_account"){
     string account_number;
    ss>>account_number;
        cout<<"Enter password: ";
        string password;
        cin>>password;
        cin.ignore();

        bank.close_account(account_number,password);
    }

    else if(command=="delete_account"){
    string account_number;
    ss>>account_number;

        cout<<"Enter password: ";
        string password;
        cin>>password;
        cin.ignore();

        bank.delete_account(account_number,password);
    }

    else if(command=="deposit"){
        string account_number;
        double amount;
        ss>>account_number>>amount;

        bank.deposit(account_number,amount);
    }

    else if(command=="withdraw"){
        string account_number;
        double amount;
        string password;
        ss>>account_number>>amount;

        cout<<"Enter password: ";
        cin>>password;
        cin.ignore();

        bank.withdraw(account_number,amount,password);
    }

    else if(command=="transfer"){
        string from;
        string to;
          double amount;
          string password;

        ss>>from>>to>>amount;
        cout<<"Enter password: ";
        cin>>password;
        cin.ignore();

        bank.transfer(from,to,amount,password);
    }

    else if(command=="get_balance"){
        string account_number;
        ss>>account_number;

        bank.get_balance(account_number);
    }

    else if(command=="get_history"){
        string account_number;
        ss>>account_number;

        bank.get_history(account_number);
    }

    else if(command=="get_transaction"){
        int transaction_id;
        ss>>transaction_id;

        bank.get_transaction(transaction_id);
    }

    else if(command=="clear_history"){
        string account_number;
        ss>>account_number;

        cout<<"Enter password: ";
        string password;
        cin>>password;
        cin.ignore();

        bank.clear_history(account_number,password);
    }

    else if(command=="reset_all"){
        bank.reset_all();
    }

    else if(command=="set_transfer_fee"){
    double amount;
    ss>>amount;
    
    if(ss.fail()||amount<0){
        cout << "Error: Invalid fee amount." << endl;
        return;
    }
    cout << fixed << setprecision(2);
    admin.setTransferFee(amount);
    cout << "Transfer fee set to " << amount << endl;}

    else if(command=="set_balance_inquiry_fee"){
    double amount;
    ss >> amount;
    if(ss.fail() || amount < 0){
        cout << "Error: Invalid fee amount." << endl;
        return;
    }
    cout << fixed << setprecision(2);
    admin.setBalanceInquiryFee(amount);
    cout << "Balance inquiry fee set to " << amount << endl;}
    
    else if(command=="show_fees"){
    FeeSettings fees = admin.showFees();

    cout << fixed << setprecision(2);
    cout << "Transfer fee: " << fees.transfer_fee << endl;
    cout << "Balance inquiry fee: " << fees.balance_inquiry_fee << endl;}
  
    else{
       cout<<"Error: Invalid command."<<endl;
    }
}
