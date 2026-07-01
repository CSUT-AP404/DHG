#include "cli/AdminCLI.h"
#include "cli/CLIHelpers.h"
#include <iostream>

void AdminCLI::run(){
    std::string input;
    std::cout << "cpp.admin started. Type help to see commands.\n";

    while(true){
        std::cout<<"cpp.admin> ";
        std::getline(std::cin, input);
        if(input=="exit"){
            break;
        }
        std::vector<std::string> args = CLIHelpers::splitCommand(input);

        if(args.size()==0){
            continue;
        }
        handleCommand(args);
    }
}

void AdminCLI::printHelp() const {
    std::cout<<"Available admin commands:\n";
    std::cout<<"set_transfer_fee <amount>\n";
    std::cout<<"set_balance_inquiry_fee <amount>\n";
    std::cout<<"show_fees\n";
    std::cout<<"help\n";
    std::cout<<"exit\n";
}

void AdminCLI::handleCommand(const std::vector<std::string>& args) {
    std::string command = args[0];

    if (command=="help"){
        if(args.size() != 1){
            std::cout << "Error: Invalid command.\n";
        } 
        else{
            printHelp();
        }
    }
    else if(command == "set_transfer_fee"){
        handleSetTransferFee(args);
    }

    else if (command == "set_balance_inquiry_fee") {
        handleSetBalanceInquiryFee(args);
    }

    else if (command == "show_fees") {
        handleShowFees(args);
    }
    
    else {
        std::cout << "Error: Invalid command.\n";
    }
}

void AdminCLI::handleSetTransferFee(const std::vector<std::string>& args) {
    if (args.size() != 2) {
        std::cout << "Error: Invalid command.\n";
        return;
    }

    double amount;

    if (!CLIHelpers::parseDouble(args[1], amount)) {
        std::cout << "Error: Invalid fee amount.\n";
        return;
    }

    std::cout << "TODO: set transfer fee to " << amount << "\n";
}

void AdminCLI::handleSetBalanceInquiryFee(const std::vector<std::string>& args) {
    if (args.size() != 2) {
        std::cout << "Error: Invalid command.\n";
        return;
    }

    double amount;

    if (!CLIHelpers::parseDouble(args[1], amount)) {
        std::cout << "Error: Invalid fee amount.\n";
        return;
    }

    std::cout << "TODO: set balance inquiry fee to " << amount << "\n";
}

void AdminCLI::handleShowFees(const std::vector<std::string>& args) {
    if (args.size() != 1) {
        std::cout << "Error: Invalid command.\n";
        return;
    }

    std::cout << "TODO: show fees\n";
}