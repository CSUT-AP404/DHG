#include"models/account.h"

// phase 2 constructor
Account::Account(std::string number, std::string owner_national_code, 
                 int branch_id, std::string password_hash)
    : number(number),
      owner_national_code(owner_national_code),
      branch_id(branch_id),
      password_hash(password_hash),
      balance(0.0),
      is_active(true)
{}

// Phase 1 constructor 
Account::Account(std::string number, int branch_id, std::string password_hash)
    : Account(number, "admin", branch_id, password_hash)  // delegate به سازنده اصلی
{}

json Account::toJson() const {
    return json{
        {"number", number},
        {"owner_national_code", owner_national_code},
        {"branch_id", branch_id},
        {"balance", balance},
        {"is_active", is_active},
        {"password_hash", password_hash}
    };
}

Account Account::fromJson(const json& j) {
    Account acc(
        j.at("number").get<std::string>(),
        j.value("owner_national_code", ""),   
        j.at("branch_id").get<int>(),
        j.at("password_hash").get<std::string>()
    );
    acc.balance = j.value("balance", 0.0);
    acc.is_active = j.value("is_active", true);
    return acc;
}
