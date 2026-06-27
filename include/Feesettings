#ifndef FEESETTINGS_H
#define FEESETTINGS_H

#include"json.hpp"

using json=nlohmann::json;

class FeeSettings{
public:
    double deposit_fee;
    double withdraw_fee;
    double transfer_same_branch_fee;
    double transfer_other_branch_fee;
    double balance_inquiry_fee;

    FeeSettings(double deposit= 0.0, double withdraw= 0.0, 
                double transfer_same= 0.0, double transfer_other= 0.0,
                double balance_inquiry= 0.0);

    static FeeSettings getDefault();

    json toJson()const;
    static FeeSettings fromJson(const json& j);
};

#endif
