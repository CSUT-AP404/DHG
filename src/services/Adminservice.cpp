#include"services/Adminservice.h"
#include<iostream>
#include<ctime>
#include<iomanip>
 
using namespace std;
 
static string now_str() {
    time_t now = time(0); tm* t = localtime(&now);
    char buf[20]; strftime(buf, 20, "%Y-%m-%d %H:%M:%S", t);
    return string(buf);
}
 static string today_str(){
    time_t now = time(0); 
    tm* t = localtime(&now);
    char buf[11]; 
    strftime(buf, 11, "%Y-%m-%d", t);
    return string(buf);
}

AdminService::AdminService(vector<AccountRequest>& requests, vector<Account>& accounts, vector<Branch>&  branches)
    :requests(requests), accounts(accounts), branches(branches)
{
    fee_settings = Storage::loadFeeSettings();
}
 
AccountRequest* AdminService::findRequest(int id){
    for(auto& r:requests) if(r.id == id) return &r;
    return nullptr;
}
Branch* AdminService::findBranch(int id){
    for(auto& b:branches) if(b.id == id) return &b;
    return nullptr;
}
 
void AdminService::setTransferFee(double amount){
    fee_settings.transfer_fee = amount;
    Storage::saveFeeSettings(fee_settings);
}

void AdminService::setBalanceInquiryFee(double amount){
    fee_settings.balance_inquiry_fee = amount;
    Storage::saveFeeSettings(fee_settings);
}

FeeSettings AdminService::showFees() const{
    return fee_settings;
}
