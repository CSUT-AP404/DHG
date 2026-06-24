
#include "models/branch.h"

Branch::Branch(int id,std::string name){
    this->id=id;
    this->name=name;
}

json Branch::toJson()const{
    return json{
        {"id",id},
        {"name",name}
    };
  }
    Branch Branch::fromJson(const json& j){
       return Branch(j["id"], j["name"]);
}