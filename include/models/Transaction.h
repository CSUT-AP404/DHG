#ifndef TRANSACTION_H
#define TRANSACTION_H
#include<string>

#include "json.hpp"

using json=nlohmann::json;


class Transaction{
     public:
     int id;
     std::string type;
     std::string date;
     std::string from_acc;
     std::string to_acc;
     double balance_after;
     double amount;
     
    Transaction(int id, std::string type, std::string from, std::string to, double amount, std::string date, double balance_after);

    json toJson()const;
    static Transaction fromJson(const json& j);
};
#endif