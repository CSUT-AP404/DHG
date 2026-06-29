#include "models/account.h"

Account::Account(std::string number, std::string owner_national_code, int branch_id, std::string password_hash){
    this->number=number;
    this->owner_national_code=owner_national_code;
    this->branch_id=branch_id;
    this->password_hash=password_hash;
    this->balance= 0.0;
    this->is_active= true;
}
json Account::toJson()const{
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
