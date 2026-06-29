#ifndef FEESETTINGS_H
#define FEESETTINGS_H

#include"json.hpp"

using json = nlohmann::json;

class FeeSettings {
public:
    double transfer_fee;
    double balance_inquiry_fee;

    FeeSettings(double transfer = 0.0, double balance_inquiry = 0.0);

    static FeeSettings getDefault();

    json toJson() const;
    static FeeSettings fromJson(const json& j);
};

#endif
