#ifndef IDGENERATOR_H
#define IDGENERATOR_H
#include <string>
using namespace std;
class IdGenerator {
public:
    static int generate_BranchId(int curr);
    static int generate_AccountSeq(int curr);
     static int generate_TransactionId(int curr);
    static string generate_AccountNumber(int branch_id,int seq);
    static string generate_IBAN(const string& account_number);

   

};

#endif