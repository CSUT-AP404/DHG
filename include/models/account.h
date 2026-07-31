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

    // Phase 2 constructor
    Account(std::string number, string owner_national_code,int branch_id,string password_hash);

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
 
#endif
