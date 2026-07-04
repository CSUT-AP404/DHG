#ifndef ADMINCLI_H
#define ADMINCLI_H

#include <string>
#include <vector>
#include "services/Adminservice.h"

class AdminCLI {
public:
    void run();

private:
    AdminService adminService;

    void printHelp() const;
    void handleCommand(const std::vector<std::string>& args);

    void handleSetTransferFee(const std::vector<std::string>& args);
    void handleSetBalanceInquiryFee(const std::vector<std::string>& args);
    void handleShowFees(const std::vector<std::string>& args);
};

#endif