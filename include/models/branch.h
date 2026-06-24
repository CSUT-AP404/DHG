#ifndef BRANCH_H
#define BRANCH_H
#include<string>

#include "json.hpp"

using json=nlohmann::json;


class Branch{
  public:
     int id;
     std::string name;
     Branch(int id,std::string name);  

    json toJson()const;
    static Branch fromJson(const json& j);
};
#endif