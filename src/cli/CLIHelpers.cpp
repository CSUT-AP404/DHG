#include "cli/CLIHelpers.h"
#include <sstream>

std::vector<std::string> CLIHelpers::splitCommand(const std::string& line) {
    std::vector<std::string> parts;
    std::stringstream ss(line);
    std::string word;
    while(ss>>word){
        parts.push_back(word);
    }
    return parts;
}

bool CLIHelpers::parseDouble(const std::string& text, double& value){
    try{
        size_t index = 0;
        value = std::stod(text, &index);
        if(index!=text.size()){
            return false;
        }

        return value>=0;
    } 
    catch(...){
        return false;
    }
}