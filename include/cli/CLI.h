#ifndef CLI_H
#define CLI_H

#include <string>
#include "../services/BankService.h"

using namespace std;

class CLI{
private:
    BankService bank;
    void handle_command(string line);
public:
    void run();
};

#endif