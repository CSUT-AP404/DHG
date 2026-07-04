#ifndef ADMINSERVICE_H
#define ADMINSERVICE_H

#include "../models/Feesettings.h"
#include "../storage/storage.h"


class AdminService{
private:
    FeeSettings fee_settings;

public:
    AdminService();

    void setTransferFee(double amount);
    void setBalanceInquiryFee(double amount);
    FeeSettings showFees() const;
};

#endif
