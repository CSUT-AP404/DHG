#ifndef USERCLI_H
#define USERCLI_H

#include <string>
#include <vector>

class UserCLI{
public:
    void run();

private:
    void printHelp() const;
    void handleCommand(const std::vector<std::string>& args);

    void handleRegister(const std::vector<std::string>& args);
    void handleLogin(const std::vector<std::string>& args);
    void handleLogout(const std::vector<std::string>& args);
    void handleCreateAccount(const std::vector<std::string>& args);
    void handleMyAccounts(const std::vector<std::string>& args);
    void handleDeleteMyAccount(const std::vector<std::string>& args);
    void handleDepositTo(const std::vector<std::string>& args);
    void handleWithdrawFrom(const std::vector<std::string>& args);
    void handleSendMoney(const std::vector<std::string>& args);
    void handleBalanceInquiry(const std::vector<std::string>& args);
    void handleDeleteMyUser(const std::vector<std::string>& args);
};

#endif