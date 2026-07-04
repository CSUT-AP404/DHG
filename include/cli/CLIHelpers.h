#ifndef CLIHELPERS_H
#define CLIHELPERS_H

#include <string>
#include <vector>

class CLIHelpers{
public:
    static std::vector<std::string> splitCommand(const std::string& line);
    static bool parseDouble(const std::string& text, double& value);
};

#endif