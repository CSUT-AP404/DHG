#include "models/Feesettings.h"

FeeSettings::FeeSettings(double transfer, double balance_inquiry)
    : transfer_fee(transfer),
      balance_inquiry_fee(balance_inquiry)
{}

FeeSettings FeeSettings::getDefault() {
    return FeeSettings(0.0, 0.0);
}

json FeeSettings::toJson() const {
    return json{
        {"transfer_fee", transfer_fee},
        {"balance_inquiry_fee", balance_inquiry_fee}
    };
}

FeeSettings FeeSettings::fromJson(const json& j) {
    return FeeSettings(
        j.value("transfer_fee", 0.0),
        j.value("balance_inquiry_fee", 0.0)
    );
}