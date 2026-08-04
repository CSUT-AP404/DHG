#ifndef USER_H
#define USER_H

#include <string>
#include "json.hpp"

using json=nlohmann::json;

class User{
public:
    std::string national_code;
    std::string password_hash;
    bool is_admin;
    int score;

    User(
    std::string national_code,
    std::string password_hash,
    bool is_admin=false,
    int score=0);
    json toJson()const;
    static User fromJson(const json& j);
};

#endif
