#include <iostream>
#include <string>
#include <vector>
#include <iomanip>

#include"services/Bankservice.h"
#include"services/Adminservice.h"
#include"models/Feesettings.h"
#include"models/account.h"
#include"models/branch.h"
#include"models/Transaction.h"
#include"storage/storage.h"
 
using namespace std;

static string trim(const string& s){
    size_t a= s.find_first_not_of(" \t\r\n");
    if(a == string::npos) return "";
    return s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}

static vector<string> tokenize(const string& line){
    vector<string> tokens; string cur; bool inQuote = false;
    for(char c:line){
        if(c == '"'){inQuote = !inQuote; }
        else if(c == ' ' && !inQuote){if(!cur.empty()){tokens.push_back(cur); cur.clear(); } }
          else{cur += c; }
      }
    if(!cur.empty())   tokens.push_back(cur);
    return tokens;
}

static string readLine(const string& prompt = "Enter password: "){
    cout<< prompt; string s; getline(cin, s); return s;
}
 


int main(){
    cout<< fixed << setprecision(2);

    BankService bank;

    vector<AccountRequest> requests = Storage::loadRequests();
    vector<Account>  accounts = Storage::loadAccounts();
    vector<Branch>  branches = Storage::loadBranches();
    vector<PayaRequest> paya_requests = Storage::loadPayaRequests();
    vector<Transaction> transactions  = Storage::loadTransactions();
   
    int next_transaction_id =1000;
    for(const auto& t:transactions)
        if(t.id > next_transaction_id) next_transaction_id = t.id;
 
    AdminService admin(requests,accounts,branches,paya_requests,transactions, next_transaction_id);
 
    string line;
    while (true){
    cout<< "> ";
    if(!getline(cin, line)) break;
    line = trim(line);
      if(line.empty()) continue;
        vector<string> args = tokenize(line);
          if(args.empty()) continue;
            const string& cmd = args[0];

        if(cmd == "exit" || cmd == "quit") {cout<< "Goodbye.\n"; break; }
 
        // ── branch management ─────────────────────────────────────────────────
         else if(cmd == "create_branch"){
             if(args.size() < 2){cout<< "Usage: create_branch <name>" << endl; continue; }
                bank.create_branch(args[1]);
                branches = Storage::loadBranches();
        }
        else if(cmd == "list_branches"){bank.list_branches(); }
 
          else if(cmd == "create_account"){
             if(args.size() < 2){cout<< "Usage: create_account <branch_id>" << endl; continue; }
              int bid;
               try{ bid = stoi(args[1]);}catch(...){cout<< "Error: Invalid branch ID." << endl; continue; }
                string pw = readLine();
                bank.create_account(bid, pw);
               accounts = Storage::loadAccounts();
        }
        else if(cmd == "close_account"){
            if(args.size()< 2){cout<< "Usage: close_account <account_number>" << endl; continue; }
            string pw = readLine();
            bank.close_account(args[1], pw);
            accounts = Storage::loadAccounts();
            }
          else if(cmd == "delete_account"){
            if(args.size()< 2){cout<< "Usage: delete_account <account_number>" << endl; continue; }
             string pw = readLine();
             bank.delete_account(args[1], pw);
               accounts= Storage::loadAccounts();
          }
        else if(cmd == "list_accounts"){bank.list_accounts(); }
 
          else if(cmd == "deposit"){
            if(args.size() < 3){cout<< "Usage: deposit <acc> <amount>" << endl; continue; }
             double amt;
              try{amt= stod(args[2]); }catch(...){cout<< "Error: Invalid amount." << endl; continue; }
            bank.deposit(args[1], amt);
        }
        else if(cmd == "withdraw"){
            if(args.size()<3){cout<< "Usage: withdraw <acc> <amount>" << endl; continue; }
            double amt;
              try{ amt = stod(args[2]); }catch(...) {cout<< "Error: Invalid amount." << endl; continue; }
                   string pw = readLine();
                       bank.withdraw(args[1], amt, pw);
        }
        else if(cmd == "transfer"){
            if(args.size() < 4){cout<< "Usage: transfer <from> <to> <amount>" << endl; continue; }
            double amt;
              try{ amt = stod(args[3]);}catch(...){cout<<"Error: Invalid amount." << endl; continue; }
                 string pw = readLine();
                  bank.transfer(args[1], args[2], amt, pw);
        }
 
           else if(cmd == "get_balance"){
               if(args.size() < 2){cout<< "Usage: get_balance <acc>" << endl; continue; }
                     bank.get_balance(args[1]);
                }
           else if(cmd == "get_history"){
            if (args.size()< 2){cout<< "Usage: get_history <acc>" << endl; continue; }
            bank.get_history(args[1]);
        }
        else if(cmd == "get_transaction"){
             if(args.size() < 2){cout<< "Usage: get_transaction <id>" << endl; continue; }
              int tid;
               try{tid = stoi(args[1]);}  catch(...){cout<< "Error: Invalid ID." << endl; continue; }
            bank.get_transaction(tid);
        }
        else if(cmd == "clear_history"){
            if(args.size()<2){cout<< "Usage: clear_history <acc>" << endl; continue; }
            string pw = readLine();
            bank.clear_history(args[1], pw);
           }
        else if(cmd == "reset_all"){
            bank.reset_all();
            string dummy; getline(cin, dummy);
              accounts = Storage::loadAccounts();
               requests.clear(); Storage::saveRequests(requests);
                paya_requests.clear(); Storage::savePayaRequests(paya_requests);
            }
 
        else if(cmd == "set_transfer_fee"){
            if(args.size()< 2){cout<< "Usage: set_transfer_fee <amount>" << endl; continue; }
              double amt;
        try{amt = stod(args[1]); } catch(...){cout<< "Error: Invalid amount." << endl; continue; }
            if(amt < 0) {cout<< "Error: Invalid fee amount." << endl; continue; }
            admin.setTransferFee(amt);
            cout<< "Transfer fee set to " << amt << "." << endl;
        }
        else if(cmd == "set_balance_inquiry_fee"){
            if(args.size()< 2){cout<< "Usage: set_balance_inquiry_fee <amount>" << endl; continue; }
            double amt;
            try{amt = stod(args[1]);} catch(...){cout<< "Error: Invalid amount." << endl; continue; }
            if(amt< 0) {cout<< "Error: Invalid fee amount." << endl; continue; }
            admin.setBalanceInquiryFee(amt);
            cout<< "Balance inquiry fee set to " << amt << "." << endl;
          }
        else if(cmd == "show_fees"){
            FeeSettings fees = admin.showFees();
            cout<< "Transfer fee:         " << fees.transfer_fee        << endl;
            cout<< "Balance inquiry fee:  " << fees.balance_inquiry_fee << endl;
           }
 
        else if(cmd == "branch_dashboard"){
            if(args.size() < 2){cout<< "Usage: branch_dashboard <branch_id>" << endl; continue; }
            int bid;
            try{bid = stoi(args[1]); } catch(...){cout<< "Error: Invalid branch ID." << endl; continue; }
            admin.branchDashboard(bid);
        }
          else if(cmd == "list_requests"){
            if(args.size() < 2){cout<< "Usage: list_requests <branch_id>" << endl; continue; }
              int bid;
               try{bid = stoi(args[1]);} catch(...){cout<< "Error: Invalid branch ID." << endl; continue; }
            admin.listRequests(bid);
             }
        else if(cmd == "approve_request"){
            if(args.size() < 2){cout<< "Usage: approve_request <request_id>" << endl; continue; }
              int rid;
                try{rid = stoi(args[1]);} catch(...){cout<< "Error: Invalid request ID." << endl; continue; }
                   admin.approveRequest(rid);
        }
        else if(cmd == "reject_request"){
            if(args.size() < 2){cout<< "Usage: reject_request <request_id>" << endl; continue; }
               int rid;
               try{ rid = stoi(args[1]);} catch(...){ cout<< "Error: Invalid request ID." << endl; continue; }
                string reason = readLine("Enter rejection reason: ");
            admin.rejectRequest(rid, reason);
        }
 
        else if(cmd == "list_paya_requests"){ admin.listPayaRequests(); }
        else if(cmd == "approve_paya"){
            if(args.size()< 2){ cout<< "Usage: approve_paya <request_id>" << endl; continue; }
              int pid;
              try{pid = stoi(args[1]);} catch(...){cout<< "Error: Invalid ID." << endl; continue; }
               admin.approvePaya(pid);
                accounts= Storage::loadAccounts();
                 transactions = Storage::loadTransactions();
        }
        else if(cmd == "reject_paya"){
            if(args.size()< 2){cout << "Usage: reject_paya <request_id>" << endl; continue; }
              int pid;
               try{pid = stoi(args[1]);} catch(...){cout<< "Error: Invalid ID." << endl; continue; }
                admin.rejectPaya(pid);
                  accounts = Storage::loadAccounts();
        }
 
        else{cout<< "Error: Invalid command." << endl;}
    }
    return 0;
}