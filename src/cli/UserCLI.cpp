#include "cli/UserCLI.h"
#include "cli/CLIHelpers.h"
#include "services/userservice.h"
#include "storage/storage.h"

#include <algorithm>
#include <cctype>
#include <iostream>
#include <string>
#include <vector>

namespace {
    std::string removeHyphens(const std::string& s) {
        std::string result;
        for (char c : s) {
            if (c != '-') result += c;
        }
        return result;
    }

    std::string resolveAccountNumber(const std::string& input,
                                     const std::vector<Account>& accounts) {
        for (const auto& acc : accounts) {
            if (acc.number == input) return acc.number;
        }

        std::string cleanedInput = removeHyphens(input);
        for (const auto& acc : accounts) {
            if (removeHyphens(acc.number) == cleanedInput) return acc.number;
        }

        return input;
    }

    std::string promptLine(const std::string& prompt) {
        std::cout << prompt << std::endl;
        std::string value;
        std::getline(std::cin, value);
        return value;
    }

    int getLastAccountSeq(const std::vector<Account>& accounts) {
        int maxSeq = 0;

        for (const auto& acc : accounts) {
            std::string digits = removeHyphens(acc.number);

            if (digits.size() >= 4) {
                std::string last4 = digits.substr(digits.size() - 4);

                bool allDigits = true;
                for (char c : last4) {
                    if (!std::isdigit(static_cast<unsigned char>(c))) {
                        allDigits = false;
                        break;
                    }
                }

                if (allDigits) {
                    maxSeq = std::max(maxSeq, std::stoi(last4));
                }
            }
        }

        return maxSeq;
    }

    int getLastTransactionId(const std::vector<Transaction>& transactions) {
        int maxId = 1000;

        for (const auto& t : transactions) {
            maxId = std::max(maxId, t.id);
        }

        return maxId;
    }

    std::vector<User> users = Storage::loadUsers();
    std::vector<Account> accounts = Storage::loadAccounts();
    std::vector<Transaction> transactions = Storage::loadTransactions();

    int next_account_seq = getLastAccountSeq(accounts);
    int next_transaction_id = getLastTransactionId(transactions);

    UserService userService(
        users,
        accounts,
        transactions,
        next_account_seq,
        next_transaction_id
    );
}

void UserCLI::run() {
    std::cout << "cpp.user started.\n";
    std::cout << "Type 'help' to see available commands.\n";

    std::string line;

    while (true) {
        std::cout << "cpp.user> ";
        std::getline(std::cin, line);
        std::vector<std::string> args = CLIHelpers::splitCommand(line);

        if (args.empty()) {
            continue;
        }

        if (args[0] == "exit") {
            break;
        }

        handleCommand(args);
    }
}

void UserCLI::printHelp() const {
    std::cout << "Available cpp.user commands:\n";
    std::cout << "signup [national_code password]\n";
    std::cout << "login [national_code password]\n";
    std::cout << "logout\n";
    std::cout << "open_account [account_password]\n";
    std::cout << "my_accounts\n";
    std::cout << "delete_my_account <account_number>\n";
    std::cout << "deposit_to <account_number> <amount>\n";
    std::cout << "withdraw_from <account_number> <amount>\n";
    std::cout << "send_money <from_account> <to_account> <amount>\n";
    std::cout << "balance_inquiry <account_number>\n";
    std::cout << "delete_my_user\n";
    std::cout << "help\n";
    std::cout << "exit\n";
}

void UserCLI::handleCommand(const std::vector<std::string>& args) {
    const std::string& command = args[0];

    if (command == "help") {
        printHelp();
    }
    else if (command == "signup") {
        handleRegister(args);
    }
    else if (command == "login") {
        handleLogin(args);
    }
    else if (command == "logout") {
        handleLogout(args);
    }
    else if (command == "open_account") {
        handleCreateAccount(args);
    }
    else if (command == "my_accounts") {
        handleMyAccounts(args);
    }
    else if (command == "delete_my_account") {
        handleDeleteMyAccount(args);
    }
    else if (command == "deposit_to") {
        handleDepositTo(args);
    }
    else if (command == "withdraw_from") {
        handleWithdrawFrom(args);
    }
    else if (command == "send_money") {
        handleSendMoney(args);
    }
    else if (command == "balance_inquiry") {
        handleBalanceInquiry(args);
    }
    else if (command == "delete_my_user") {
        handleDeleteMyUser(args);
    }
    else {
        std::cout << "Error: Invalid command.\n";
    }
}

void UserCLI::handleRegister(const std::vector<std::string>& args) {
    if (args.size() != 1 && args.size() != 3) {
        std::cout << "Error: Invalid command.\n";
        return;
    }

    std::string nationalCode;
    std::string password;

    if (args.size() == 3) {
        nationalCode = args[1];
        password = args[2];
    }
    else {
        nationalCode = promptLine("Enter national code:");
        password = promptLine("Enter user password:");
    }

    userService.signup(nationalCode, password);
}

void UserCLI::handleLogin(const std::vector<std::string>& args) {
    if (args.size() != 1 && args.size() != 3) {
        std::cout << "Error: Invalid command.\n";
        return;
    }

    std::string nationalCode;
    std::string password;

    if (args.size() == 3) {
        nationalCode = args[1];
        password = args[2];
    }
    else {
        nationalCode = promptLine("Enter national code:");
        password = promptLine("Enter user password:");
    }

    userService.login(nationalCode, password);
}

void UserCLI::handleLogout(const std::vector<std::string>& args) {
    if (args.size() != 1) {
        std::cout << "Error: Invalid command.\n";
        return;
    }

    userService.logout();
}

void UserCLI::handleCreateAccount(const std::vector<std::string>& args) {
    if (args.size() != 1 && args.size() != 2) {
        std::cout << "Error: Invalid command.\n";
        return;
    }

    std::string accountPassword;

    if (args.size() == 2) {
        accountPassword = args[1];
    }
    else {
        accountPassword = promptLine("Enter account password:");
    }

    userService.openAccount(accountPassword);
}

void UserCLI::handleMyAccounts(const std::vector<std::string>& args) {
    if (args.size() != 1) {
        std::cout << "Error: Invalid command.\n";
        return;
    }

    userService.myAccounts();
}

void UserCLI::handleDeleteMyAccount(const std::vector<std::string>& args) {
    if (args.size() != 2 && args.size() != 3) {
        std::cout << "Error: Invalid command.\n";
        return;
    }

    std::string accountNumber = resolveAccountNumber(args[1], accounts);
    std::string accountPassword;

    if (args.size() == 3) {
        accountPassword = args[2];
    }
    else {
        accountPassword = promptLine("Enter account password:");
    }

    userService.deleteMyAccount(accountNumber, accountPassword);
}

void UserCLI::handleDepositTo(const std::vector<std::string>& args) {
    if (args.size() != 3) {
        std::cout << "Error: Invalid command.\n";
        return;
    }

    double amount;

    if (!CLIHelpers::parseDouble(args[2], amount)) {
        std::cout << "Error: Amount must be positive.\n";
        return;
    }

    std::string accountNumber = resolveAccountNumber(args[1], accounts);
    userService.depositTo(accountNumber, amount);
}

void UserCLI::handleWithdrawFrom(const std::vector<std::string>& args) {
    if (args.size() != 3 && args.size() != 4) {
        std::cout << "Error: Invalid command.\n";
        return;
    }

    double amount;

    if (!CLIHelpers::parseDouble(args[2], amount)) {
        std::cout << "Error: Amount must be positive.\n";
        return;
    }

    std::string accountPassword;

    if (args.size() == 4) {
        accountPassword = args[3];
    }
    else {
        accountPassword = promptLine("Enter account password:");
    }

    std::string accountNumber = resolveAccountNumber(args[1], accounts);
    userService.withdrawFrom(accountNumber, amount, accountPassword);
}

void UserCLI::handleSendMoney(const std::vector<std::string>& args) {
    if (args.size() != 4 && args.size() != 5) {
        std::cout << "Error: Invalid command.\n";
        return;
    }

    double amount;

    if (!CLIHelpers::parseDouble(args[3], amount)) {
        std::cout << "Error: Amount must be positive.\n";
        return;
    }

    std::string accountPassword;

    if (args.size() == 5) {
        accountPassword = args[4];
    }
    else {
        accountPassword = promptLine("Enter account password:");
    }

    std::string fromAccount = resolveAccountNumber(args[1], accounts);
    std::string toAccount = resolveAccountNumber(args[2], accounts);

    userService.sendMoney(fromAccount, toAccount, amount, accountPassword);
}

void UserCLI::handleBalanceInquiry(const std::vector<std::string>& args) {
    if (args.size() != 2) {
        std::cout << "Error: Invalid command.\n";
        return;
    }

    std::string accountNumber = resolveAccountNumber(args[1], accounts);
    userService.balanceInquiry(accountNumber);
}

void UserCLI::handleDeleteMyUser(const std::vector<std::string>& args) {
    if (args.size() != 1 && args.size() != 2) {
        std::cout << "Error: Invalid command.\n";
        return;
    }

    std::string userPassword;

    if (args.size() == 2) {
        userPassword = args[1];
    }
    else {
        userPassword = promptLine("Enter user password:");
    }

    userService.deleteMyUser(userPassword);
}