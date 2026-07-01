#ifndef RESULT_H
#define RESULT_H

#include <string>

struct Result {
    bool ok;
    std::string error;
};

struct TxnResult{
    bool ok;
    std::string error;
    int transaction_id = 0;
    double new_balance = 0.0;
    double fee = 0.0;
};

struct BalanceResult{
    bool ok;
    std::string error;
    double balance=0.0;
    double fee=0.0;
};

#endif