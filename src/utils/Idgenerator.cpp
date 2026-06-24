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
