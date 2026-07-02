#ifndef CLI_H
#define CLI_H

#include <string>
#include "../services/Bankservice.h"
#include "../services/Adminservice.h"

using namespace std;

class CLI{
private:
    BankService bank;
    AdminService admin;
    
    void handle_command(string line);
public:
    void run();
};

#endif