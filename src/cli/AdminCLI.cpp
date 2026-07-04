#include "cli/AdminCLI.h"
#include "cli/CLIHelpers.h"
#include <iostream>
#include <iomanip>

void AdminCLI::run() {
    std::string input;

    while (std::getline(std::cin, input)) {
        if (input == "exit")
            break;

        std::vector<std::string> args = CLIHelpers::splitCommand(input);

        if (args.empty())
            continue;

        handleCommand(args);
    }
}

void AdminCLI::printHelp() const {
    std::cout << "set_transfer_fee <amount>\n";
    std::cout << "set_balance_inquiry_fee <amount>\n";
    std::cout << "show_fees\n";
}

void AdminCLI::handleCommand(const std::vector<std::string>& args) {
    const std::string& command = args[0];

    if (command == "help") {
        printHelp();
    }
    else if (command == "set_transfer_fee") {
        handleSetTransferFee(args);
    }
    else if (command == "set_balance_inquiry_fee") {
        handleSetBalanceInquiryFee(args);
    }
    else if (command == "show_fees") {
        handleShowFees(args);
    }
    else {
        std::cout << "Error: Invalid command." << std::endl;
    }
}

void AdminCLI::handleSetTransferFee(
    const std::vector<std::string>& args
) {
    if (args.size() != 2) {
        std::cout << "Error: Invalid command." << std::endl;
        return;
    }

    double amount;

    if (!CLIHelpers::parseDouble(args[1], amount)) {
        std::cout << "Error: Invalid fee amount." << std::endl;
        return;
    }

    adminService.setTransferFee(amount);

    std::cout << std::fixed << std::setprecision(2);
    std::cout << "Transfer fee set to "
              << amount
              << std::endl;
}

void AdminCLI::handleSetBalanceInquiryFee(
    const std::vector<std::string>& args
) {
    if (args.size() != 2) {
        std::cout << "Error: Invalid command." << std::endl;
        return;
    }

    double amount;

    if (!CLIHelpers::parseDouble(args[1], amount)) {
        std::cout << "Error: Invalid fee amount." << std::endl;
        return;
    }

    adminService.setBalanceInquiryFee(amount);

    std::cout << std::fixed << std::setprecision(2);
    std::cout << "Balance inquiry fee set to "
              << amount
              << std::endl;
}

void AdminCLI::handleShowFees(
    const std::vector<std::string>& args
) {
    if (args.size() != 1) {
        std::cout << "Error: Invalid command." << std::endl;
        return;
    }

    FeeSettings fees = adminService.showFees();

    std::cout << std::fixed << std::setprecision(2);
    std::cout << "Transfer fee: "
              << fees.transfer_fee
              << std::endl;

    std::cout << "Balance inquiry fee: "
              << fees.balance_inquiry_fee
              << std::endl;
}