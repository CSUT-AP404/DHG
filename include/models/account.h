#ifndef ACCOUNT_H
#define ACCOUNT_H
#include<string>
#include"json.hpp"

using json=nlohmann::json;
using namespace std;

class Account{
public:
    string number;
    string owner_national_code;   
    int branch_id;
    double balance;
    bool is_active;
    string password_hash;
    string iban;

    // Phase 2 constructor
    Account(string number, string owner_national_code,int branch_id,string password_hash);

    // Phase 1 constructor
    Account(string number, int branch_id,string password_hash);

    json toJson()const;
    static Account fromJson(const json& j);
};

class AccountRequest{
public:
    int id;
    string national_code;   
    int branch_id;
    string status;
    string date;          
    string reason;         
 
    AccountRequest(int id,string national_code, int branch_id,string status,string date,string reason= "");
 
    json toJson()const;
    static AccountRequest fromJson(const json& j);
};
 
class OTP{
public:
    string account_number;
    string code;
    time_t expires_at;
 
    OTP(string account_number, string code, time_t expires_at);
 
    bool isExpired()const{return time(0) > expires_at; }
    int  secondsLeft()const{
        long s=(long)expires_at - (long)time(0);
        return s>0 ? (int)s : 0;
    }
 
    json toJson() const;
    static OTP fromJson(const json& j);
};
 
class PayaRequest{
public:
    int    id;
    string from_account;
    string destination_iban;
    double amount;
    string status;
    int    transaction_id;   
 
    PayaRequest(int id, string from_account, string destination_iban,double amount, string status = "PENDING",int transaction_id = -1);
 
    json toJson()const;
    static PayaRequest fromJson(const json& j);
};
 
#endif
