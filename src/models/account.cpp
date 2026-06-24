#include "models/account.h"

Account::Account(std::string number, int branch_id, std::string password_hash){
    this->number=number;
    this->branch_id=branch_id;
    this->password_hash=password_hash;
    this->balance= 0.0;
    this->is_active= true;
}
json Account::toJson()const{
    return json{
        {"number", number},
        {"branch_id", branch_id},
        {"balance", balance},
        {"is_active", is_active},
        {"password_hash", password_hash}
    };
}

Account Account::fromJson(const json& j) {
    Account acc(j["number"], j["branch_id"], j["password_hash"]);
    acc.balance = j["balance"];
    acc.is_active = j["is_active"];
    return acc;
}