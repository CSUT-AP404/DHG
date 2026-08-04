#include<iostream>
#include<string>
#include<vector>
#include<iomanip>

#include"services/userservice.h"
#include"storage/storage.h"
#include"models/user.h"
#include"models/account.h"
#include"models/Transaction.h"
#include"models/branch.h"

using namespace std;

static string trim(const string& s){
    size_t a= s.find_first_not_of(" \t\r\n");
    if(a == string::npos) return "";
    size_t b= s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

static vector<string> tokenize(const string& line){
    vector<string> tokens; string cur; bool inQuote = false;
    for(char c:line){
        if(c == '"'){inQuote = !inQuote;}
        else if(c == ' ' && !inQuote){if(!cur.empty()){tokens.push_back(cur); cur.clear(); } }
        else{cur += c; }
    }
    if (!cur.empty()) tokens.push_back(cur);
    return tokens;
}

static string stripDashes(const string& num){
    string r; for(char c:num) if(c != '-') r += c; return r;
}

static string readLine(const string& prompt){
    cout<< prompt; string s; getline(cin, s); return trim(s);
}

static void printHelp(){
    cout
        << "\n--- User & Session ---\n"
        << "  signup\n"
        << "  login\n"
        << "  logout\n"

        << "\n--- Branches & Account Requests ---\n"
        << "  list_branches\n"
        << "  request_account <branch_id>\n"
        << "  my_requests\n"
        << "  cancel_request <request_id>\n"
        << "  activate_account <request_id>\n"

        << "\n--- My Accounts ---\n"
        << "  my_accounts\n"
        << "  my_rank\n"
        << "  delete_my_account <account_number>\n"

        << "\n--- Financial Operations ---\n"
        << "  deposit_to <account_number> <amount>\n"
        << "  withdraw_from <account_number> <amount>\n"
        << "  send_money <from_account> <to_account> <amount>\n"
        << "  balance_inquiry <account_number>\n"

        << "\n--- Phase 3 Operations ---\n"
        << "  request_OTP <account_number>\n"
        << "  online_payment <from_account> <to_account> <amount>\n"
        << "  show_iban <account_number>\n"
        << "  paya_transfer <from_account> <destination_iban> <amount>\n"
        << "  export_history <account_number>\n"

        << "\n--- User Management ---\n"
        << "  delete_my_user\n"

        << "\n  help | exit\n\n";
}


static const vector<string> INVALID_CMDS ={
    "create_branch","list_accounts","create_account","close_account",
    "delete_account","deposit","withdraw","transfer",
    "get_balance","get_history","get_transaction","clear_history","reset_all",
    "set_transfer_fee","set_balance_inquiry_fee","show_fees",
    "branch_dashboard","list_requests","approve_request","reject_request",
    "list_paya_requests","approve_paya","reject_paya",
    "open_account"
};

static bool isInvalidCmd(const string& cmd){
    for(const auto& c :INVALID_CMDS) if(c == cmd) return true;
    return false;
}

int main(){
    cout << fixed << setprecision(2);

    vector<User>  users= Storage::loadUsers();
    vector<Account> accounts= Storage::loadAccounts();
    vector<Transaction>   transactions= Storage::loadTransactions();
    vector<AccountRequest> requests= Storage::loadRequests();
    vector<Branch>   branches= Storage::loadBranches();
    vector<OTP>  otps= Storage::loadOTPs();
    vector<PayaRequest>   paya_requests= Storage::loadPayaRequests();
 
    int next_account_seq= 0;
    int next_transaction_id= 1000;
    int next_request_id= 2001;
    int next_paya_id= 5001;
 
    for(const auto& a:accounts){
        const string& num = a.number;
        if(num.size() >= 4){
            try{ int seq = stoi(num.substr(num.size()-4)); 
                if(seq > next_account_seq) next_account_seq = seq; }
            catch(...){}
        }
    }
    for(const auto& t: transactions)
        if(t.id > next_transaction_id) next_transaction_id = t.id;
    for(const auto& r:requests)
        if(r.id >= next_request_id) next_request_id = r.id + 1;
 for(const auto& p : paya_requests)
        if(p.id >= next_paya_id) next_paya_id = p.id + 1;
 
    UserService userService(users,accounts,transactions,requests,otps,paya_requests,
    next_account_seq,next_transaction_id,next_request_id,next_paya_id);
 ;


    string line;
    while(true){
        cout<< "> ";
 if(!getline(cin, line)) break;
    line = trim(line);
     if(line.empty()) continue;
      vector<string> args = tokenize(line);
       if(args.empty()) continue;
        const string& cmd = args[0];

         if(cmd == "exit" || cmd == "quit"){cout<< "Goodbye.\n"; break; }
         else if(cmd == "help"){
            printHelp();
        }
      
          else if (cmd == "signup"){
            string nc = readLine("Enter national code: ");
            string pw = readLine("Enter password: ");
            userService.signup(nc, pw);
           }
          else if(cmd == "login"){
            string nc = readLine("Enter national code: ");
            string pw = readLine("Enter password: ");
            userService.login(nc, pw);
            }
        else if(cmd == "logout"){ userService.logout(); }

        else if(cmd == "list_branches"){userService.listBranches(branches); }

        // account requests
        else if(cmd == "request_account"){
            if(args.size() < 2){ cout<< "Usage: request_account <branch_id>\n"; continue; }
            int bid; try{ bid = stoi(args[1]);} catch(...){cout<< "Error: Invalid branch ID.\n"; continue; }
            userService.requestAccount(bid, branches);
        }
        else if(cmd == "my_requests"){userService.myRequests(); }
         else if(cmd == "cancel_request") {
            if(args.size() < 2){cout<< "Usage: cancel_request <request_id>\n"; continue; }
              int rid; try{rid = stoi(args[1]);} catch(...){cout<< "Error: Invalid request ID.\n"; continue; }
              userService.cancelRequest(rid);
         }
          else if(cmd == "activate_account"){
            if(args.size() < 2){cout<< "Usage: activate_account <request_id>\n"; continue; }
            int rid; try{rid= stoi(args[1]);} catch(...){cout<< "Error: Invalid request ID.\n"; continue; }
            string pw= readLine("Enter account password: ");
            userService.activateAccount(rid, pw);
           } 

        // bank accounts
           else if(cmd == "my_accounts"){userService.myAccounts();}
            else if(cmd == "delete_my_account"){
            string acc = args.size() >= 2 ? stripDashes(args[1]):stripDashes(readLine("Enter account number: "));
            string pw = readLine("Enter account password: ");
            userService.deleteMyAccount(acc, pw);
           }
           else if(cmd == "my_rank"){userService.myRank();}

        // transactions
        else if(cmd == "deposit_to"){
            string acc; double amount;
            if(args.size() >= 3){acc = stripDashes(args[1]); 
                try{ amount = stod(args[2]); } catch (...){cout<< "Error: Invalid amount.\n"; continue; } }
            else if(args.size() == 2){acc = stripDashes(args[1]); try{ amount = stod(readLine("Enter amount: ")); } catch (...) {cout<< "Error: Invalid amount.\n"; continue; } }
            else{acc = stripDashes(readLine("Enter account number: ")); try{ amount = stod(readLine("Enter amount: ")); } catch (...) {cout<< "Error: Invalid amount.\n"; continue; } }
            userService.depositTo(acc, amount);
            }
             else if(cmd == "withdraw_from"){
               string acc; double amount;
                if(args.size() >= 3){ acc = stripDashes(args[1]); try{ amount = stod(args[2]); } catch(...) { cout<< "Error: Invalid amount.\n"; continue; } }
                 else if(args.size() == 2){ acc = stripDashes(args[1]); try{amount = stod(readLine("Enter amount: ")); } catch(...) { cout<< "Error: Invalid amount.\n"; continue; } }
                else{ acc = stripDashes(readLine("Enter account number: ")); try{amount = stod(readLine("Enter amount: ")); } catch(...) { cout<< "Error: Invalid amount.\n"; continue; } }
              string pw = readLine("Enter account password: ");
            userService.withdrawFrom(acc, amount, pw);
          }
        else if(cmd == "send_money"){
              string frm, to; double amount;
                if(args.size() >= 4) { frm = stripDashes(args[1]); to = stripDashes(args[2]); try { amount = stod(args[3]); } catch (...) { cout << "Error: Invalid amount.\n"; continue; } }
                else{ frm = stripDashes(readLine("Enter source account: ")); to = stripDashes(readLine("Enter destination account: ")); try { amount = stod(readLine("Enter amount: ")); } catch (...) { cout << "Error: Invalid amount.\n"; continue; } }
                  string pw = readLine("Enter account password: ");
                      userService.sendMoney(frm, to, amount, pw);
            }
        else if(cmd == "balance_inquiry"){
            string acc= args.size() >= 2 ? stripDashes(args[1]): stripDashes(readLine("Enter account number: "));
            userService.balanceInquiry(acc);
        }
        //---for phase3
        
          else if(cmd == "request_OTP"){
            if(args.size() < 2) { cout<< "Usage: request_OTP <account_number>" << endl; continue; }
            userService.requestOTP(stripDashes(args[1]));
            }
             else if(cmd == "online_payment"){
               if(args.size() < 4) {cout<< "Usage: online_payment <from> <to> <amount>" << endl; continue; }
                string frm = stripDashes(args[1]), to = stripDashes(args[2]);
                 double amount;
            try{amount = stod(args[3]); } catch(...){cout<< "Error: Invalid amount." << endl; continue; }
              string otp = readLine("Enter OTP: ");
                   userService.onlinePayment(frm, to, amount, otp);
        }
 
        else if(cmd == "show_iban"){
                if(args.size() < 2){cout<< "Usage: show_iban <account_number>" << endl; continue; }
            userService.showIBAN(stripDashes(args[1]));
        }
        else if(cmd == "paya_transfer"){
              if(args.size() < 4){cout<< "Usage: paya_transfer <from> <dest_iban> <amount>" << endl; continue; }
                string frm  = stripDashes(args[1]);
                 string iban = args[2];
               double amount;
            try{amount = stod(args[3]); } catch(...){cout<< "Error: Invalid amount." << endl; continue; }
              string pw = readLine("Enter account password: ");
                  userService.payaTransfer(frm, iban, amount, pw);
        }
        
 
        else if(cmd == "export_history"){
            if(args.size() < 2){ cout<< "Usage: export_history <account_number>" << endl; continue;}
            userService.exportHistory(stripDashes(args[1]));
             }
          else if(cmd == "delete_my_user"){
            string pw = readLine("Enter your user password: ");
            userService.deleteMyUser(pw);
                   }

        else if(isInvalidCmd(cmd)){cout<< "Error: Invalid command." << endl; }
        else{ cout << "Error: Invalid command." << endl; }
                 }
    return 0;
}