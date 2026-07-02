#include "services/Adminservice.h"

AdminService::AdminService(){
    fee_settings = Storage::loadFeeSettings();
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
