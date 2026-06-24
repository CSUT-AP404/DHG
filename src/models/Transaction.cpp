#include "models/Transaction.h"

Transaction::Transaction(int id, std::string type, std::string from, std::string to, double amount, std::string date, double balance_after)
{
    this->id=id;
    this->date=date;
    this->type=type;
    this->from_acc=from;
    this->to_acc=to;
    this->amount=amount;
    this->balance_after=balance_after;
}
json Transaction::toJson() const {
    return json{
        {"id",id},
        {"date",date},
        {"type",type},
        {"from_acc",from_acc},
        {"to_acc",to_acc},
        {"amount",amount},
        {"balance_after",balance_after}
    };
}
Transaction Transaction::fromJson(const json& j) {
    return Transaction(
        j["id"],
        j["type"],
        j["from_acc"],
        j["to_acc"],
        j["amount"],
        j["date"],
        j["balance_after"]
    );
}

