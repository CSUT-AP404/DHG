#include"models/account.h"
using namespace std;
// phase 2 constructor
Account::Account(string number, string owner_national_code,
                 int branch_id, string password_hash)
    : number(number),
      owner_national_code(owner_national_code),
      branch_id(branch_id),
      balance(0.0),
      is_active(true),
      password_hash(password_hash)
{}

// Phase 1 constructor
Account::Account(string number, int branch_id, string password_hash)
    : Account(number, "admin", branch_id, password_hash)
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
        j.at("number").get<string>(),
        j.value("owner_national_code", ""),   
        j.at("branch_id").get<int>(),
        j.at("password_hash").get<string>()
    );
    acc.balance = j.value("balance", 0.0);
    acc.is_active = j.value("is_active", true);
    return acc;
}

//-------------------------------------------------------------------------

AccountRequest::AccountRequest(int id,string national_code, int branch_id,string status,string date,string reason)
    : id(id),
      national_code(national_code),
      branch_id(branch_id),
      status(status),
      date(date),
      reason(reason)
{}
 
json AccountRequest::toJson() const {
    return json{
        {"id", id},
        {"national_code", national_code},
        {"branch_id",branch_id},
        {"status",status},
        {"date", date},
        {"reason",        reason}
    };
}
 
AccountRequest AccountRequest::fromJson(const json& j) {
    return AccountRequest(
        j.at("id").get<int>(),
        j.at("national_code").get<string>(),
        j.at("branch_id").get<int>(),
        j.at("status").get<string>(),
        j.at("date").get<string>(),
        j.value("reason", "")
    );
}