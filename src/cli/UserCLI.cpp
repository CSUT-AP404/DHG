#include "cli/UserCLI.h"
#include "cli/CLIHelpers.h"

#include <iostream>

void UserCLI::run() {
    std::cout << "cpp.user started.\n";
    std::cout << "Type 'help' to see available commands.\n";

    std::string line;

    while (true) {
        std::cout << "cpp.user> ";
        std::getline(std::cin, line);
        std::vector<std::string> args = CLIHelpers::splitCommand(line);

        if (args.empty()){
            continue;
        }
        if(args[0]=="exit"){
            break;
        }

        handleCommand(args);
    }
}

void UserCLI::printHelp() const {
    std::cout << "Available cpp.user commands:\n";
    std::cout << "register <national_code> <password>\n";
    std::cout << "login <national_code> <password>\n";
    std::cout << "logout\n";
    std::cout << "create_account <account_password>\n";
    std::cout << "my_accounts\n";
    std::cout << "delete_my_account <account_number>\n";
    std::cout << "deposit_to <account> <amount>\n";
    std::cout << "withdraw_from <account> <amount>\n";
    std::cout << "send_money <from> <to> <amount>\n";
    std::cout << "balance_inquiry <account>\n";
    std::cout << "delete_my_user\n";
    std::cout << "help\n";
    std::cout << "exit\n";
}

void UserCLI::handleCommand(const std::vector<std::string>& args) {
    const std::string& command = args[0];

    if (command == "help") {
        printHelp();
    }
    else if (command == "register") {
        handleRegister(args);
    }
    else if (command == "login") {
        handleLogin(args);
    }
    else if (command == "logout") {
        handleLogout(args);
    }
    else if (command == "create_account") {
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
    if (args.size() != 3) {
        std::cout << "Error: Invalid command.\n";
        return;
    }
    std::cout<<"TODO: register user\n";
}

void UserCLI::handleLogin(const std::vector<std::string>& args) {
    if (args.size() != 3) {
        std::cout << "Error: Invalid command.\n";
        return;
    }
    std::cout << "TODO: login user\n";
}

void UserCLI::handleLogout(const std::vector<std::string>& args){
    if (args.size() != 1) {
        std::cout << "Error: Invalid command.\n";
        return;
    }

    std::cout << "TODO: logout user\n";
}

void UserCLI::handleCreateAccount(const std::vector<std::string>& args){
    if (args.size() != 2) {
        std::cout << "Error: Invalid command.\n";
        return;
    }
    std::cout << "TODO: create account\n";
}
void UserCLI::handleMyAccounts(const std::vector<std::string>& args) {
    if (args.size() != 1) {
        std::cout << "Error: Invalid command.\n";
        return;
    }

    std::cout << "TODO: show my accounts\n";
}

void UserCLI::handleDeleteMyAccount(const std::vector<std::string>& args) {
    if (args.size() != 2) {
        std::cout << "Error: Invalid command.\n";
        return;
    }

    std::cout << "TODO: delete my account\n";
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

    std::cout << "TODO: deposit to account\n";
}

void UserCLI::handleWithdrawFrom(const std::vector<std::string>& args) {
    if (args.size() != 3) {
        std::cout << "Error: Invalid command.\n";
        return;
    }

    double amount;
    if (!CLIHelpers::parseDouble(args[2], amount)) {
        std::cout << "Error: Amount must be positive.\n";
        return;
    }

    std::cout << "TODO: withdraw from account\n";
}

void UserCLI::handleSendMoney(const std::vector<std::string>& args) {
    if (args.size() != 4) {
        std::cout << "Error: Invalid command.\n";
        return;
    }

    double amount;
    if (!CLIHelpers::parseDouble(args[3], amount)) {
        std::cout << "Error: Amount must be positive.\n";
        return;
    }

    std::cout << "TODO: send money\n";
}

void UserCLI::handleBalanceInquiry(const std::vector<std::string>& args) {
    if (args.size() != 2) {
        std::cout << "Error: Invalid command.\n";
        return;
    }

    std::cout << "TODO: balance inquiry\n";
}

void UserCLI::handleDeleteMyUser(const std::vector<std::string>& args) {
    if (args.size() != 1) {
        std::cout << "Error: Invalid command.\n";
        return;
    }

    std::cout << "TODO: delete my user\n";
}