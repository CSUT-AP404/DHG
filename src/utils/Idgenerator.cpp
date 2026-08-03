#include "utils/Idgenerator.h"
#include <sstream>
#include <iomanip>
#include <string>
#include <cstdlib>
#include <ctime>

static std::string formatTo4Digits(int num){
    std::ostringstream oss;
    oss<<std::setw(4)<<std::setfill('0')<<(num%10000);
    return oss.str();
   }

int IdGenerator::generate_BranchId(int curr){
    if(curr==0)
        return 10001;
    return curr+1;
 }

int IdGenerator::generate_AccountSeq(int curr){
    return curr+1;
}

int IdGenerator::generate_TransactionId(int curr){
    if(curr==0)
        return 1001;
    return curr+1;
}

std::string IdGenerator::generate_AccountNumber(int branch_id,int seq){
    static bool seeded=false;
    if(!seeded){
        srand((unsigned)time(NULL));
        seeded=true;
      }

    std::string bank="5022";

    int part1=rand()%10000;
    int part2=rand()%10000;
     std::string p1=formatTo4Digits(part1);
     std::string p2=formatTo4Digits(part2);
     std::string p3=formatTo4Digits(seq);

    return bank+"-"+p1+"-"+p2+"-"+p3;
}
//------phase3

string IdGenerator::generate_IBAN(const string& account_number){
    string bban= string(6, '0') + account_number;
 
    string mod_input= bban + "182700";
     long long remainder = 0;
    for(char c:mod_input){
        remainder = remainder * 10 + (c - '0');
        remainder %= 97;
    }
 
    int check=98 - (int)remainder;
 
    // raw IBAN: IR + 2-digit check + 22-digit bban
    ostringstream raw;
    raw<< "IR" << setw(2) << setfill('0') << check << bban;
    string iban=raw.str();
     string formatted=iban.substr(0, 4);
    for(int i = 4; i<(int)iban.size(); i += 4) {
        formatted+= " ";
        formatted+= iban.substr(i, 4);
    }
    return formatted;
}