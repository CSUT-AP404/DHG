
#include <iostream>
#include <string>
#include <vector>
#include <iomanip>

#include "services/Bankservice.h"
#include "services/Adminservice.h"
#include "models/Feesettings.h"
#include "storage/storage.h"

using namespace std;

static vector<string> tokenize(const string& line) {
    vector<string> tokens;
    string cur;
    bool inQuote = false;
    for (char c : line) {
        if (c == '"') {
            inQuote = !inQuote;
        } else if (c == ' ' && !inQuote) {
            if (!cur.empty()) { tokens.push_back(cur); cur.clear(); }
        } else {
            cur += c;
        }
    }
    if (!cur.empty()) tokens.push_back(cur);
    return tokens;
}

static string trim(const string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}


static string readPassword(const string& prompt = "Enter password: ") {
    cout << prompt;
    string pw;
    getline(cin, pw);
    return pw;
}


static void printHelp() {
    cout <<
        "\n--- Branch Management ---\n"
        "  create_branch <name>\n"
        "  list_branches\n"
        "\n--- Account Management ---\n"
        "  create_account <branch_id>\n"
        "  close_account  <account_number>\n"
        "  delete_account <account_number>\n"
        "  list_accounts\n"
        "\n--- Financial Operations ---\n"
        "  deposit  <account_number> <amount>\n"
        "  withdraw <account_number> <amount>\n"
        "  transfer <from_account>  <to_account> <amount>\n"
        "\n--- History & Inquiry ---\n"
        "  get_balance     <account_number>\n"
        "  get_history     <account_number>\n"
        "  get_transaction <transaction_id>\n"
        "  clear_history   <account_number>\n"
        "\n--- Data Management ---\n"
        "  reset_all\n"
        "\n--- Fee Settings (Phase 2) ---\n"
        "  set_transfer_fee        <amount>\n"
        "  set_balance_inquiry_fee <amount>\n"
        "  show_fees\n"
        "\n--- Rankings (Phase 3) ---\n"
        "  show_rankings\n"
        "\n  help | exit\n\n";
}


int main() {
    cout << fixed << setprecision(2);

    // Services load their own data from JSON in their constructors
    BankService bank;
   vector<AccountRequest> requests = Storage::loadRequests();
   vector<User> users = Storage::loadUsers();
   vector<PayaRequest> paya_requests = Storage::loadPayaRequests();
   
   AdminService admin(
    users,
    requests,
    bank.getAccounts(),
    bank.getBranches(),
    paya_requests,
    bank.getTransactions(),
    bank.getNextTransactionId()
);
    cout << "=== Bank Administration System ===\n"
         << "Type 'help' for a list of commands.\n\n";

    string line;
    while (true) {
        cout << "> ";
        if (!getline(cin, line)) break;   // EOF / pipe closed

        line = trim(line);
        if (line.empty()) continue;

        vector<string> args = tokenize(line);
        if (args.empty()) continue;
        const string& cmd = args[0];

        // ── exit ──────────────────────────────────────────────
        if (cmd == "exit" || cmd == "quit") {
            cout << "Goodbye.\n";
            break;
        }

        // ── help ──────────────────────────────────────────────
        else if (cmd == "help") {
            printHelp();
        }

        // ── branch management ─────────────────────────────────
        else if (cmd == "create_branch") {
            if (args.size() < 2) {
                cout << "Usage: create_branch <name>\n"; continue;
            }
            bank.create_branch(args[1]);
        }
        else if (cmd == "list_branches") {
            bank.list_branches();
        }
        else if (cmd == "approve_request") {
            if (args.size() < 2) {
                cout << "Usage: approve_request <request_id>\n";
                continue;
            }
            int request_id;
            try {
                request_id = stoi(args[1]);
            }
            catch (...) {
                cout<< "Error: Invalid request ID.\n";
                continue;
            }
            admin.approveRequest(request_id);
        }

        // ── account management ────────────────────────────────
        else if (cmd == "create_account") {
            if (args.size() < 2) {
                cout << "Usage: create_account <branch_id>\n"; continue;
            }
            int branch_id;
            try { branch_id = stoi(args[1]); }
            catch (...) { cout << "Error: Invalid branch ID.\n"; continue; }
            string pw = readPassword();
            bank.create_account(branch_id, pw);
        }
        else if (cmd == "close_account") {
            if (args.size() < 2) {
                cout << "Usage: close_account <account_number>\n"; continue;
            }
            string pw = readPassword();
            bank.close_account(args[1], pw);
        }
        else if (cmd == "delete_account") {
            if (args.size() < 2) {
                cout << "Usage: delete_account <account_number>\n"; continue;
            }
            string pw = readPassword();
            bank.delete_account(args[1], pw);
        }
        else if (cmd == "list_accounts") {
            bank.list_accounts();
        }

        // ── financial operations ──────────────────────────────
        else if (cmd == "deposit") {
            if (args.size() < 3) {
                cout << "Usage: deposit <account_number> <amount>\n"; continue;
            }
            double amount;
            try { amount = stod(args[2]); }
            catch (...) { cout << "Error: Invalid amount.\n"; continue; }
            bank.deposit(args[1], amount);
        }
        else if (cmd == "withdraw") {
            if (args.size() < 3) {
                cout << "Usage: withdraw <account_number> <amount>\n"; continue;
            }
            double amount;
            try { amount = stod(args[2]); }
            catch (...) { cout << "Error: Invalid amount.\n"; continue; }
            string pw = readPassword();
            bank.withdraw(args[1], amount, pw);
        }
        else if (cmd == "transfer") {
            if (args.size() < 4) {
                cout << "Usage: transfer <from> <to> <amount>\n"; continue;
            }
            double amount;
            try { amount = stod(args[3]); }
            catch (...) { cout << "Error: Invalid amount.\n"; continue; }
            string pw = readPassword();
            bank.transfer(args[1], args[2], amount, pw);
        }

        // ── history & inquiry ─────────────────────────────────
        else if (cmd == "get_balance") {
            if (args.size() < 2) {
                cout << "Usage: get_balance <account_number>\n"; continue;
            }
            bank.get_balance(args[1]);
        }
        else if (cmd == "get_history") {
            if (args.size() < 2) {
                cout << "Usage: get_history <account_number>\n"; continue;
            }
            bank.get_history(args[1]);
        }
        else if (cmd == "get_transaction") {
            if (args.size() < 2) {
                cout << "Usage: get_transaction <transaction_id>\n"; continue;
            }
            int tid;
            try { tid = stoi(args[1]); }
            catch (...) { cout << "Error: Invalid transaction ID.\n"; continue; }
            bank.get_transaction(tid);
        }
        else if (cmd == "clear_history") {
            if (args.size() < 2) {
                cout << "Usage: clear_history <account_number>\n"; continue;
            }
            string pw = readPassword();
            bank.clear_history(args[1], pw);
        }

        // ── data management ───────────────────────────────────
        else if (cmd == "reset_all") {
            // BankService::reset_all() uses cin>> internally,
            // so we just call it directly; it prints its own prompt.
            bank.reset_all();
            // consume the leftover newline that cin>> leaves behind
            string dummy;
            getline(cin, dummy);
        }

        // ── fee settings (Phase 2) ────────────────────────────
        else if (cmd == "set_transfer_fee") {
            if (args.size() < 2) {
                cout << "Usage: set_transfer_fee <amount>\n"; continue;
            }
            double amount;
            try { amount = stod(args[1]); }
            catch (...) { cout << "Error: Invalid amount.\n"; continue; }
            if (amount < 0) { cout << "Error: Invalid fee amount.\n"; continue; }
            admin.setTransferFee(amount);
            cout << "Transfer fee set to " << amount << ".\n"; // already fixed precision
        }
        else if (cmd == "set_balance_inquiry_fee") {
            if (args.size() < 2) {
                cout << "Usage: set_balance_inquiry_fee <amount>\n"; continue;
            }
            double amount;
            try { amount = stod(args[1]); }
            catch (...) { cout << "Error: Invalid amount.\n"; continue; }
            if (amount < 0) { cout << "Error: Invalid fee amount.\n"; continue; }
            admin.setBalanceInquiryFee(amount);
            cout << "Balance inquiry fee set to " << amount << ".\n";
        }
        else if (cmd == "show_fees") {
            FeeSettings fees = admin.showFees();
            cout << "Transfer fee:         " << fees.transfer_fee        << "\n";
            cout << "Balance inquiry fee:  " << fees.balance_inquiry_fee << "\n";
        }
        else if (cmd == "show_rankings") {
            admin.showRankings();
        }

        // ── unknown command ───────────────────────────────────
        else {
            cout << "Error: Invalid command.\n";
        }
    }

    return 0;
}