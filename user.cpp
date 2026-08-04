#include <iostream>
#include <string>
#include <vector>
#include <iomanip>
#include <algorithm>

#include "include/services/userservice.h"
#include "include/storage/storage.h"
#include "include/models/user.h"
#include "include/models/account.h"
#include "include/models/Transaction.h"


using namespace std;

// ── helpers ───────────────────────────────────────────────────

static string trim(const string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

// Tokenize on spaces; quoted strings become one token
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

// Strip dashes so "5022-1234-5678-0001" -> "5022123456780001"
// UserService stores and searches by the raw 16-char form.
static string stripDashes(const string& num) {
    string result;
    result.reserve(num.size());
    for (char c : num) if (c != '-') result += c;
    return result;
}

static string readLine(const string& prompt) {
    cout << prompt;
    string s;
    getline(cin, s);
    return trim(s);
}

static void printHelp() {
    cout <<
        "\n--- Authentication ---\n"
        "  signup          — create a new user account\n"
        "  login           — log in\n"
        "  logout          — log out\n"
                "\n--- Bank Accounts ---\n"
        "  list_branches                       — list all branches\n"
        "  request_account <branch_id>         — submit an account request\n"
        "  my_requests                         — list your account requests\n"
        "  cancel_request <request_id>         — cancel a request\n"
        "  activate_account <request_id>       — activate an approved account\n"
        "  my_accounts                         — list your bank accounts\n"
        "  delete_my_account <account_number>  — delete a bank account\n"
        "\n--- Transactions ---\n"
        "  deposit_to      <account_number> <amount>\n"
        "  withdraw_from   <account_number> <amount>\n"
        "  send_money      <from_account>   <to_account> <amount>\n"
        "  balance_inquiry <account_number>\n"
        "\n--- User Management ---\n"
        "  delete_my_user      — permanently delete your user account\n"
        "\n  help | exit\n\n";
}

// ── admin-only commands that must print "Invalid command" here ─
static const vector<string> ADMIN_CMDS = {
    "create_branch",
    "create_account", "close_account", "list_accounts",
    "deposit", "withdraw", "transfer",
    "get_balance", "get_history", "get_transaction",
    "clear_history", "reset_all",
    "set_transfer_fee", "set_balance_inquiry_fee", "show_fees"
};

static bool isAdminCmd(const string& cmd) {
    for (const auto& c : ADMIN_CMDS)
        if (c == cmd) return true;
    return false;
}

// =============================================================
int main() {
    cout << fixed << setprecision(2);

    // ── Load all shared data once at startup ──────────────────
vector<User>           users        = Storage::loadUsers();
vector<Account>        accounts     = Storage::loadAccounts();
vector<Transaction>    transactions = Storage::loadTransactions();
vector<AccountRequest> requests     = Storage::loadRequests();
vector<Branch>         branches     = Storage::loadBranches();

    // Derive sequence counters from existing data
    int next_account_seq    = 0;
    int next_transaction_id = 1000;
    int next_request_id = 2001;

    for (const auto& a : accounts) {
        const string& num = a.number;
        if (num.size() >= 4) {
            try {
                int seq = stoi(num.substr(num.size() - 4));
                if (seq > next_account_seq) next_account_seq = seq;
            } catch (...) {}
        }
    }
    for (const auto& t : transactions) {
        if (t.id > next_transaction_id) next_transaction_id = t.id;
    }

    for (const auto& r : requests) {
    if (r.id >= next_request_id)
        next_request_id = r.id + 1;
    }

    // UserService holds references — mutations are visible here
    // and are persisted inside the service methods automatically.
    UserService userService(users, accounts, transactions, requests,
                        next_account_seq, next_transaction_id,
                        next_request_id);

    cout << "=== Bank User System ===\n"
         << "Type 'help' for a list of commands.\n\n";

    string line;
    while (true) {
        cout << "> ";
        if (!getline(cin, line)) break;

        line = trim(line);
        if (line.empty()) continue;

        vector<string> args = tokenize(line);
        if (args.empty()) continue;
        const string& cmd = args[0];

        // ── exit ───────────────────────────────────────────────
        if (cmd == "exit" || cmd == "quit") {
            cout << "Goodbye.\n";
            break;
        }

        // ── help ───────────────────────────────────────────────
        else if (cmd == "help") {
            printHelp();
        }

        // ── authentication ─────────────────────────────────────
        else if (cmd == "signup") {
            string nc = readLine("Enter national code: ");
            string pw = readLine("Enter password: ");
            userService.signup(nc, pw);
        }
        else if (cmd == "login") {
            string nc = readLine("Enter national code: ");
            string pw = readLine("Enter password: ");
            userService.login(nc, pw);
        }
        else if (cmd == "logout") {
            userService.logout();
        }

        // ── bank accounts ──────────────────────────────────────
        else if (cmd == "list_branches") {
            userService.listBranches(branches);
        }
        else if(cmd == "request_account"){
            if(args.size() != 2){
        cout << "Error: Invalid command.\n";
        continue;
    }

    try {
        size_t pos = 0;
        int branchId = stoi(args[1], &pos);

        if (pos != args[1].size()) {
            cout << "Error: Invalid command.\n";
            continue;
        }

        userService.requestAccount(branchId, branches);
    }
    catch (...) {
        cout << "Error: Invalid command.\n";
    }
}
else if (cmd == "my_requests") {
    userService.myRequests();
}
else if (cmd == "cancel_request") {
    if (args.size() != 2) {
        cout << "Error: Invalid command.\n";
        continue;
    }

    try {
        size_t pos = 0;
        int requestId = stoi(args[1], &pos);

        if (pos != args[1].size()) {
            cout << "Error: Invalid command.\n";
            continue;
        }

        userService.cancelRequest(requestId);
    }
    catch (...) {
        cout << "Error: Invalid command.\n";
    }
}
else if (cmd == "activate_account") {
    if (args.size() != 2) {
        cout << "Error: Invalid command.\n";
        continue;
    }

    try {
        size_t pos = 0;
        int requestId = stoi(args[1], &pos);

        if (pos != args[1].size()) {
            cout << "Error: Invalid command.\n";
            continue;
        }

        string password = readLine("Enter account password: ");
        userService.activateAccount(requestId, password);
    }
    catch (...) {
        cout << "Error: Invalid command.\n";
    }
}
        else if (cmd == "my_accounts") {
            userService.myAccounts();
        }
        else if (cmd == "delete_my_account") {
            // accept: delete_account [account_number]
            string accNum;
            if (args.size() >= 2)
                accNum = stripDashes(args[1]);
            else
                accNum = stripDashes(readLine("Enter account number: "));
            string pw = readLine("Enter account password: ");
            userService.deleteMyAccount(accNum, pw);
        }

        // ── transactions ───────────────────────────────────────
        else if (cmd == "deposit_to") {
            // accept: deposit_to <account> <amount>
            string accNum;
            double amount;
            if (args.size() >= 3) {
                accNum = stripDashes(args[1]);
                try { amount = stod(args[2]); }
                catch (...) { cout << "Error: Invalid amount.\n"; continue; }
            } else if (args.size() == 2) {
                accNum = stripDashes(args[1]);
                string amtStr = readLine("Enter amount: ");
                try { amount = stod(amtStr); }
                catch (...) { cout << "Error: Invalid amount.\n"; continue; }
            } else {
                accNum = stripDashes(readLine("Enter account number: "));
                string amtStr = readLine("Enter amount: ");
                try { amount = stod(amtStr); }
                catch (...) { cout << "Error: Invalid amount.\n"; continue; }
            }
            userService.depositTo(accNum, amount);
        }
        else if (cmd == "withdraw_from") {
            // accept: withdraw_from <account> <amount>
            string accNum;
            double amount;
            if (args.size() >= 3) {
                accNum = stripDashes(args[1]);
                try { amount = stod(args[2]); }
                catch (...) { cout << "Error: Invalid amount.\n"; continue; }
            } else if (args.size() == 2) {
                accNum = stripDashes(args[1]);
                string amtStr = readLine("Enter amount: ");
                try { amount = stod(amtStr); }
                catch (...) { cout << "Error: Invalid amount.\n"; continue; }
            } else {
                accNum = stripDashes(readLine("Enter account number: "));
                string amtStr = readLine("Enter amount: ");
                try { amount = stod(amtStr); }
                catch (...) { cout << "Error: Invalid amount.\n"; continue; }
            }
            string pw = readLine("Enter account password: ");
            userService.withdrawFrom(accNum, amount, pw);
        }
        else if (cmd == "send_money") {
            // accept: send_money <from> <to> <amount>
            string fromAcc, toAcc;
            double amount;
            if (args.size() >= 4) {
                fromAcc = stripDashes(args[1]);
                toAcc   = stripDashes(args[2]);
                try { amount = stod(args[3]); }
                catch (...) { cout << "Error: Invalid amount.\n"; continue; }
            } else if (args.size() == 3) {
                fromAcc = stripDashes(args[1]);
                toAcc   = stripDashes(args[2]);
                string amtStr = readLine("Enter amount: ");
                try { amount = stod(amtStr); }
                catch (...) { cout << "Error: Invalid amount.\n"; continue; }
            } else {
                fromAcc = stripDashes(readLine("Enter source account number: "));
                toAcc   = stripDashes(readLine("Enter destination account number: "));
                string amtStr = readLine("Enter amount: ");
                try { amount = stod(amtStr); }
                catch (...) { cout << "Error: Invalid amount.\n"; continue; }
            }
            string pw = readLine("Enter account password: ");
            userService.sendMoney(fromAcc, toAcc, amount, pw);
        }
        else if (cmd == "balance_inquiry") {
            string accNum;
            if (args.size() >= 2)
                accNum = stripDashes(args[1]);
            else
                accNum = stripDashes(readLine("Enter account number: "));
            userService.balanceInquiry(accNum);
        }

        // ── user management ────────────────────────────────────
        else if (cmd == "delete_my_user") {
            string pw = readLine("Enter your user password: ");
            userService.deleteMyUser(pw);
        }

        // ── admin/unknown commands ─────────────────────────────
        else if (isAdminCmd(cmd)) {
            cout << "Error: Invalid command.\n";
        }
        else {
            cout << "Error: Invalid command.\n";
        }
    }

    return 0;
}