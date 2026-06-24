#ifndef HASH_H
#define HASH_H

#include<string>

class Hash{
public:
    static std::string generate_Password(const std::string& Password);
    
    static bool isPasswordCorrect(const std::string& inputPassword,const std::string& savedHash);
};

#endif
