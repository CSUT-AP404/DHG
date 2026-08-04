#include "models/user.h"

User::User(
    std::string national_code,
    std::string password_hash,
    bool is_admin,
    int score
)
    : national_code(national_code),
      password_hash(password_hash),
      is_admin(is_admin),
      score(score)
{}
std::string User::getLevel() const {
    if(score < 5) return "Bronze";
    if(score < 10) return "Silver";
    if(score < 15) return "Gold";
    return "Diamond";
}
void User::changeScore(int amount) {
    score += amount;
}

json User::toJson() const {
    return json{
        {"national_code", national_code},
        {"password_hash", password_hash},
        {"is_admin", is_admin},
        {"score", score}
    };
}

User User::fromJson(const json& j) {
    return User(
        j.at("national_code").get<std::string>(),
        j.at("password_hash").get<std::string>(),
        j.value("is_admin", false),
        j.value("score", 0)
    );
}
