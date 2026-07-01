#ifndef ACCOUNT_H
#define ACCOUNT_H
#include<string>
#include"json.hpp"

using json=nlohmann::json;

class Account{
public:
    std::string number;
    std::string owner_national_code;   
    int branch_id;
    double balance;
    bool is_active;
    std::string password_hash;

    // Phase 2 constructor
    Account(std::string number, std::string owner_national_code, 
            int branch_id, std::string password_hash);

    // Phase 1 constructor
    Account(std::string number, int branch_id, std::string password_hash);

    json toJson()const;
    static Account fromJson(const json& j);
};

#endif
