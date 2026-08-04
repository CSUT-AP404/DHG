#include"models/account.h"
#include"utils/Idgenerator.h"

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
{
    iban = IdGenerator::generate_IBAN(number);
}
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
        {"password_hash", password_hash},
         {"iban",iban}

    };
}

Account Account::fromJson(const json& j) {
    Account acc(
        j.at("number").get<string>(),
        j.value("owner_national_code", ""),   
        j.at("branch_id").get<int>(),
        j.at("password_hash").get<string>()
    );
    acc.balance= j.value("balance", 0.0);
    acc.is_active= j.value("is_active", true);
    acc.iban= j.value("iban", IdGenerator::generate_IBAN(acc.number));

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
        {"reason", reason}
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
//------otp
OTP::OTP(string account_number, string code, time_t expires_at)
    : account_number(account_number), code(code), expires_at(expires_at)
{}
 
json OTP::toJson()const{
    return json{
        {"account_number", account_number},
        {"code", code},
        {"expires_at",(long long)expires_at}
    };
}
 
OTP OTP::fromJson(const json& j){
    return OTP(
        j.at("account_number").get<string>(),
        j.at("code").get<string>(),
        (time_t)j.at("expires_at").get<long long>()
    );
}
 
//------paya
PayaRequest::PayaRequest(int id, string from_account, string destination_iban,double amount, string status, int transaction_id)
    : id(id), from_account(from_account), destination_iban(destination_iban),
      amount(amount), status(status), transaction_id(transaction_id)
{}
 
json PayaRequest::toJson()const{
    return json{
        {"id",id},
        {"from_account", from_account},
        {"destination_iban", destination_iban},
        {"amount", amount},
        {"status", status},
        {"transaction_id",transaction_id}
    };
}
 
PayaRequest PayaRequest::fromJson(const json& j) {
    return PayaRequest(
        j.at("id").get<int>(),
        j.at("from_account").get<string>(),
        j.at("destination_iban").get<string>(),
        j.at("amount").get<double>(),
        j.value("status", "PENDING"),
        j.value("transaction_id", -1)
    );
}
 