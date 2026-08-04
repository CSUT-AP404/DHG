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
