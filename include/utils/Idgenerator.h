#ifndef IDGENERATOR_H
#define IDGENERATOR_H
#include <string>

class IdGenerator {
public:
    static int generate_BranchId(int curr);
    static int generate_AccountSeq(int curr);
     static int generate_TransactionId(int curr);
    static std::string generate_AccountNumber(int branch_id,int seq);
   

};

#endif