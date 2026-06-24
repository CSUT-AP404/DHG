#include "utils/Hash.h"
#include "utils/picosha2.h"


std::string Hash::generate_Password(const std::string& password){
    return picosha2::hash256_hex_string(password);
}

bool Hash::isPasswordCorrect(const std::string& inputPassword,const std::string& savedHash){
    std::string inputHash=picosha2::hash256_hex_string(inputPassword);
    return inputHash==savedHash;
}
