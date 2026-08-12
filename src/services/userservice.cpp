#include"services/userservice.h"
#include<iostream>
#include<sstream>
#include<iomanip>
#include<ctime>
#include<cstdlib>
#include<fstream>
 

using namespace std;

static string get_current_time(){
    time_t now = time(0);
    tm* ltm = localtime(&now);
    char buffer[20];
    strftime(buffer, 20, "%Y-%m-%d %H:%M:%S", ltm);
    return string(buffer);
}

static string formatAccountNumber(const string& num){
    if(num.size() != 16) return num;
    return num.substr(0,4)+"-"+num.substr(4,4)+"-"+num.substr(8,4)+"-"+num.substr(12,4);
}

static string stripSpaces(const string& s){
    string r; for(char c:s) if(c != ' ') r += c; return r;
}
 
static string generateOTPCode(){
    srand((unsigned int)time(0));
    int n = rand() % 900000 + 100000;
    return to_string(n);
}
 

UserService::UserService(vector<User>&  users,vector<Account>&  accounts,vector<Transaction>&    transactions,vector<AccountRequest>& requests,
 vector<OTP>&  otps,vector<PayaRequest>&   paya_requests,int& next_account_seq,int& next_transaction_id,
int& next_request_id,int& next_paya_id)
    : users(users), accounts(accounts), transactions(transactions),
      requests(requests), otps(otps), paya_requests(paya_requests),
      next_account_seq(next_account_seq),
      next_transaction_id(next_transaction_id),
      next_request_id(next_request_id),
      next_paya_id(next_paya_id)
{
    fee_settings = Storage::loadFeeSettings();
}
 
void UserService::saveAll(){
    Storage::saveUsers(users);
    Storage::saveAccounts(accounts);
    Storage::saveTransactions(transactions);
    Storage::saveRequests(requests);
    Storage::saveOTPs(otps);
    Storage::savePayaRequests(paya_requests);

}

User* UserService::findUser(const string& national_code){
    for(auto& u:users)
        if(u.national_code == national_code) return &u;
    return nullptr;
}
Account* UserService::findAccount(const string& account_number){
    string needle; for(char c:account_number) if(c!='-') needle+=c;
    for(auto& a:accounts){
        string stored; for(char c:a.number) if(c!='-') stored+=c;
        if(stored == needle) return &a;
    }
    return nullptr;
}
AccountRequest* UserService::findRequest(int id){
    for(auto& r:requests) if(r.id == id) return &r;
    return nullptr;
}
OTP* UserService::findOTP(const string& account_number){
    for(auto& o:otps) if(o.account_number == account_number) return &o;
    return nullptr;
}
 
Account* UserService::findByIBAN(const string& iban){
    string clean = stripSpaces(iban);
    for(auto& a:accounts)
        if(stripSpaces(a.iban) == clean) return &a;
    return nullptr;
}
 
 

bool UserService::isValidNationalCode(const string& code){
    if(code.size() < 8 || code.size() > 10) return false;
    for(char c : code) if (c < '0' || c > '9') return false;
    string padded = code;
    while(padded.size() < 10) padded = "0" + padded;

    int sum= 0;
    for(int i = 0;i < 9; ++i){
        int digit= padded[i] - '0';
        sum += digit * (10 - i);
    }
    int remainder= sum % 11;
    int control= padded[9] - '0';
    if(remainder< 2) return control == remainder;
    return control== (11- remainder);
}

// ---------------- session ----------------

void UserService::signup(const string& national_code, const string& password){
    if(current_user != nullptr){ cout<< "Error: User already logged in."<< endl; return; }
    if(!isValidNationalCode(national_code)){ cout<< "Error: Invalid national code."<< endl; return; }
    if(findUser(national_code) != nullptr){ cout<< "Error: User already exists."<< endl; return; }

    User u(national_code, Hash::generate_Password(password), false);
    users.push_back(u);
    cout<< "User created."<< endl;
    saveAll();
}

void UserService::login(const string& national_code, const string& password){
    if(current_user != nullptr){ cout << "Error: User already logged in."<< endl; return; }
    User* u = findUser(national_code);
    if(u== nullptr){ cout<< "Error: User not found."<< endl; return; }
    if(!Hash::isPasswordCorrect(password, u->password_hash)){ cout<< "Error: Wrong user password."<< endl; return; }

    current_user= u;
    cout<<"Logged in."<< endl;
}

void UserService::logout(){
    if(current_user== nullptr){ cout<< "Error: No user logged in."<< endl; return; }
    current_user= nullptr;
    cout<< "Logged out."<< endl;
}

void UserService::listBranches(const vector<Branch>& branches){
    if(branches.empty()) { cout<< "Error: No branches available."<< endl; return; }
    for(const auto& b: branches)
        cout<< b.id<< " | "<< b.name<< endl;
}
 
// ---------------- accountrequests----------------
void UserService::requestAccount(int branch_id, const vector<Branch>& branches){
    if(!current_user){ cout<< "Error: No user logged in."<< endl; return; }
 
   
    bool found = false;
    for(const auto& b : branches) if (b.id == branch_id){ found = true; break; }
    if(!found){ cout<< "Error: Branch not found."<< endl; return; }
 
    const string& nc= current_user->national_code;
 
    // Rule: pending or approved request counts as "having an account" in that branch
    for(const auto& r:requests){
        if(r.national_code == nc && r.branch_id == branch_id &&
            (r.status == "PENDING" || r.status == "APPROVED")){
            cout<< "Error: You already have a pending or active account in this branch."<< endl;
            return;
        }
    }
    // Also check actual activated accounts in that branch
    for(const auto& a:accounts) {
        if(a.owner_national_code == nc && a.branch_id == branch_id){
            cout<< "Error: You already have a pending or active account in this branch."<< endl;
            return;
        }
    }
 
    requests.push_back(AccountRequest(next_request_id, nc, branch_id, "PENDING",get_current_time()));
    cout<< "Request submitted. ID: "<< next_request_id << endl;
    next_request_id++;
    saveAll();
}
 
void UserService::myRequests(){
    if(!current_user){ cout<< "Error: No user logged in." << endl; return; }
    const string& nc = current_user->national_code;
    for(const auto& r:requests) {
        if(r.national_code != nc) continue;
        // pad status to 9 chars for alignment
        string status= r.status;
        while(status.size() < 9) status += " ";
        cout<< r.id << " | Branch: " << r.branch_id
             << " | Status: " << status << "| ";
        if (r.status == "REJECTED")
            cout<< "Reason: " << r.reason;
        else
            cout<< r.date;
        cout<< endl;
    }
}
 
void UserService::cancelRequest(int request_id){
    if(!current_user){ cout<< "Error: No user logged in." << endl; return; }
    AccountRequest* r = findRequest(request_id);
    if(!r){cout<< "Error: Request not found."  << endl; return; }
    if(r->national_code != current_user->national_code){ cout<< "Error: Request does not belong to user." << endl; return; }
    if(r->status != "PENDING" && r->status != "APPROVED"){ cout<< "Error: Request is not cancellable."    << endl; return; }
    r->status= "CANCELLED";
    r->date=get_current_time();
    cout<< "Request " << request_id << " cancelled." << endl;
    saveAll();
}
 
void UserService::activateAccount(int request_id, const string& acc_password){
    if(!current_user){cout<< "Error: No user logged in." << endl; return; }
    AccountRequest* r= findRequest(request_id);
    if(!r){ cout<< "Error: Request not found."              << endl; return; }
      if(r->national_code != current_user->national_code){ cout << "Error: Request does not belong to user." << endl; return; }
       if(r->status != "APPROVED"){cout<< "Error: Request is not approved."        << endl; return; }
 
    next_account_seq= IdGenerator::generate_AccountSeq(next_account_seq);
    string accNum;
    do{
        accNum= IdGenerator::generate_AccountNumber(r->branch_id, next_account_seq);
    } while(findAccount(accNum) != nullptr);
 
    accounts.push_back(Account(accNum, current_user->national_code,r->branch_id, Hash::generate_Password(acc_password)));
     r->status= "ACTIVATED";
    r->date=get_current_time();
    current_user->changeScore(3);
 
    cout<< "Account activated. Number: " << formatAccountNumber(accNum) << endl;
    saveAll();
}
 //---------------------account

void UserService::myAccounts(){
    if(current_user == nullptr){cout<< "Error: No user logged in." << endl; return; }
    for(auto& a:accounts){
        if(a.owner_national_code == current_user->national_code){
            cout<< formatAccountNumber(a.number) << " | Balance: "
                 << fixed << setprecision(2) << a.balance << endl;
        }
    }
}

void UserService::myRank() {
    if(current_user == nullptr) {
        cout << "Error: No user logged in." << endl;
        return;
    }

    int rank = 1;
bool currentUserSeen = false;

for(const auto& user : users) {
    if(user.national_code == current_user->national_code) {
        currentUserSeen = true;
        continue;
    }

    if(user.score > current_user->score) {
        rank++;
    } else if(user.score == current_user->score && !currentUserSeen) {
        rank++;
    }
}

    cout << "Rank : " << rank << endl;
    cout << "Score: " << current_user->score << endl;
    cout << "Level: " << current_user->getLevel() << endl;
}

void UserService::deleteMyAccount(const string& account_number, const string& account_password){
    if(current_user == nullptr){ cout << "Error: No user logged in." << endl; return; }
    Account* acc= findAccount(account_number);
    if(acc == nullptr){cout<< "Error: Account not found." << endl; return; }
    if(acc->owner_national_code != current_user->national_code){
        cout<< "Error: Account does not belong to user." << endl; return;
    }
    if(!Hash::isPasswordCorrect(account_password, acc->password_hash)){
        cout<< "Error: Wrong account password." << endl; return;
    }
    if(acc->balance> 0){cout<< "Error: Account balance is positive." << endl; return; }

    vector<Account> remaining;
    for(auto& a:accounts) if(a.number != account_number) remaining.push_back(a);
    accounts= remaining;
    current_user->changeScore(-2);

    cout<< "Account deleted." << endl;
    saveAll();
}

// ---------------- money ----------------

void UserService::depositTo(const string& account_number, double amount){
    if(amount <= 0){cout<< "Error: Amount must be positive." << endl; return; }
    Account* acc =findAccount(account_number);
    if(acc == nullptr){cout<< "Error: Account not found." << endl; return; }

    acc->balance += amount;
    next_transaction_id++;
    Transaction t(next_transaction_id, "DEPOSIT", "", account_number, amount, get_current_time(), acc->balance);
    transactions.push_back(t);
    if(current_user != nullptr) {
    current_user->changeScore(1);}

    cout<< "Transaction ID: " << next_transaction_id << endl;
    cout<< "New balance: " << fixed << setprecision(2) << acc->balance << endl;
    saveAll();
}

void UserService::withdrawFrom(const string& account_number, double amount, const string& account_password){
    if(current_user == nullptr){ cout<< "Error: No user logged in." << endl; return; }
    if(amount <= 0){cout<< "Error: Amount must be positive." << endl; return; }
    Account* acc = findAccount(account_number);
    if(acc == nullptr){cout<< "Error: Account not found." << endl; return; }
    if(acc->owner_national_code != current_user->national_code){
        cout<<"Error: Account does not belong to user." << endl; return;
    }
    if(!Hash::isPasswordCorrect(account_password, acc->password_hash)){
        cout<< "Error: Wrong account password." << endl; return;
    }
    if(amount> acc->balance){cout<< "Error: Insufficient funds." << endl; return; }

    acc->balance -= amount;
    next_transaction_id++;
    Transaction t(next_transaction_id, "WITHDRAWAL", account_number, "", amount, get_current_time(), acc->balance);
    transactions.push_back(t);
    current_user->changeScore(1);

    cout<< "Transaction ID: " << next_transaction_id << endl;
    cout<< "New balance: " << fixed << setprecision(2) << acc->balance << endl;
    saveAll();
}

void UserService::sendMoney(const string& from, const string& to, double amount, const string& account_password){
    if(current_user == nullptr){ cout << "Error: No user logged in." << endl; return; }
    if(amount<= 0){cout << "Error: Amount must be positive." << endl; return; }

    Account* fromAcc = findAccount(from);
    if(fromAcc == nullptr){cout<< "Error: Source account not found." << endl; return; }
    if(fromAcc->owner_national_code != current_user->national_code){
        cout<< "Error: Account does not belong to user." << endl; return;
    }
    if(!Hash::isPasswordCorrect(account_password, fromAcc->password_hash)){
        cout<< "Error: Wrong account password." << endl; return;
    }
    Account* toAcc= findAccount(to);
    if(toAcc == nullptr){cout<< "Error: Destination account not found." << endl; return; }

    fee_settings= Storage::loadFeeSettings();
    double fee= fee_settings.transfer_fee;
    if(amount + fee > fromAcc->balance){cout<< "Error: Insufficient funds." << endl; return; }

    fromAcc->balance -=(amount + fee);
    toAcc->balance +=amount;

    next_transaction_id++;
    Transaction t(next_transaction_id, "TRANSFER", from, to, amount, get_current_time(), fromAcc->balance);
    transactions.push_back(t);
    current_user->changeScore(2);

    cout<< "Transaction ID: " << next_transaction_id << endl;
    cout<< "Transfer fee: " << fixed << setprecision(2) << fee << endl;
    cout<< "New balance: " << fixed << setprecision(2) << fromAcc->balance << endl;
    saveAll();
}

void UserService::balanceInquiry(const string& account_number){
    if(current_user == nullptr){ cout<< "Error: No user logged in." << endl; return; }
    Account* acc = findAccount(account_number);
    if(acc == nullptr){cout<< "Error: Account not found." << endl; return; }
    if(acc->owner_national_code != current_user->national_code){
        cout<< "Error: Account does not belong to user." << endl; return;
    }

    fee_settings =Storage::loadFeeSettings();
    double fee= fee_settings.balance_inquiry_fee;
    if(fee> acc->balance){cout<< "Error: Insufficient funds." << endl; return; }

    acc->balance -= fee;
    current_user->changeScore(1);
    cout<< "Balance inquiry fee: " << fixed << setprecision(2) << fee << endl;
    cout<< "Balance: " << fixed << setprecision(2) << acc->balance << endl;
    saveAll();
}

// ── Phase 4: OTP ──────────────────────────────────────────────────────────────
void UserService::requestOTP(const string& acc_number){
    if(!current_user) {cout<< "Error: No user logged in." << endl; return; }
    Account* acc = findAccount(acc_number);
    if(!acc){ cout<< "Error: Account not found."    << endl; return; }
    if(acc->owner_national_code != current_user->national_code){cout<< "Error: Account does not belong to user." << endl; return; }
 
    OTP* existing=findOTP(acc_number);
    if(existing && !existing->isExpired()) {
        cout<< "OTP: " << existing->code << endl;
        cout<< "expires in " << existing->secondsLeft() << " seconds" << endl;
        return;
    }
     if(existing){
        vector<OTP> rem;
        for(const auto& o : otps)
            if(o.account_number != acc_number) rem.push_back(o);
        otps = rem;
    }
 
    string code=generateOTPCode();
    time_t expires=time(0) + 120;
    otps.push_back(OTP(acc_number, code, expires));
    cout<< "OTP: " << code << endl;
    cout<< "expires in 120 seconds" << endl;
    Storage::saveOTPs(otps);
}

 
// ── Phase 4: online payment ───────────────────────────────────────────────────
void UserService::onlinePayment(const string& from, const string& to,double amount, const string& otp_code){
    if(!current_user){ cout<< "Error: No user logged in."      << endl; return; }
    if(amount <= 0){ cout<< "Error: Amount must be positive." << endl; return; }
    if(amount > LIMIT_ONLINE){ cout<< "Error: Transaction limit exceeded." << endl; return; }
 
    Account* src=findAccount(from);
    if(!src){cout<< "Error: Source account not found."      << endl; return; }
    if(src->owner_national_code != current_user->national_code){ cout << "Error: Account does not belong to user." << endl; return; }
 
    // OTP checks — expiry before validity
      OTP* otp = findOTP(from);
    if(!otp || otp->isExpired()){cout<< "Error: OTP expired."  << endl; return; }
    if(otp->code != otp_code){cout<< "Error: Invalid OTP."  << endl; return; }
 
       Account* dst = findAccount(to);
       if(!dst){cout<< "Error: Destination account not found." << endl; return; }
        if(amount > src->balance){cout<< "Error: Insufficient funds." << endl; return; }
    src->balance -= amount;
    dst->balance += amount;
    // Invalidate OTP after successful use
    vector<OTP> rem;
    for(const auto& o : otps) if(o.account_number != from) rem.push_back(o);
    otps = rem;
 
    next_transaction_id++;
    transactions.push_back(Transaction(next_transaction_id, "ONLINE_PAYMENT",from, to, amount, get_current_time(), src->balance));
    cout<< "Payment successful." << endl;
    cout<< "Transaction ID: " << next_transaction_id << endl;
    cout<< "New balance: " << fixed << setprecision(2) << src->balance << endl;
    saveAll();
}
// ── Phase 4: IBAN & Paya ──────────────────────────────────────────────────────
void UserService::showIBAN(const string& acc_number){
    if(!current_user) {cout<< "Error: No user logged in." << endl; return; }
    Account* acc = findAccount(acc_number);
    if(!acc){cout<< "Error: Account not found."             << endl; return; }
    if(acc->owner_national_code != current_user->national_code){cout<< "Error: Account does not belong to user." << endl; return; }
    cout<< "IBAN: " << acc->iban << endl;
}
 
void UserService::payaTransfer(const string& from_account,const string& destination_iban,double amount, const string& acc_password) {
    if(!current_user){cout<< "Error: No user logged in."      << endl; return; }
    if(amount <= 0){cout<< "Error: Amount must be positive." << endl; return; }
    if(amount > LIMIT_PAYA){cout<< "Error: Transaction limit exceeded." << endl; return; }
 
    Account* src= findAccount(from_account);
    if(!src){cout<< "Error: Source account not found."      << endl; return; }
    if(src->owner_national_code != current_user->national_code){cout<< "Error: Account does not belong to user." << endl; return; }
    if(!Hash::isPasswordCorrect(acc_password, src->password_hash)){cout<< "Error: Wrong account password."   << endl; return; }
 
    Account* dst= findByIBAN(destination_iban);
    if(!dst){cout<< "Error: Invalid destination IBAN" << endl; return; }
 
    if(amount > src->balance){cout<< "Error: Insufficient funds" << endl; return; }
 
    src->balance -= amount;
 
    paya_requests.push_back(PayaRequest(next_paya_id,from_account,destination_iban,amount));
    cout<< "Paya request registered" << endl;
    cout<< "Request ID: " << next_paya_id << endl;
    cout<< "Status: Pending" << endl;
    next_paya_id++;
    saveAll();
}
 
// ---------------- user deletion ----------------

void UserService::deleteMyUser(const string& user_password){
    if(current_user == nullptr){ cout << "Error: No user logged in." << endl; return; }
    if(!Hash::isPasswordCorrect(user_password, current_user->password_hash)){
        cout<< "Error: Wrong user password." << endl; return;
    }
    for(auto& a:accounts){
        if(a.owner_national_code == current_user->national_code){
            cout<< "Error: User has accounts." << endl; return;
        }
    }
    current_user->changeScore(-3);

    string code=current_user->national_code;
    vector<User> remaining;
    for(auto& u:users) if(u.national_code != code) remaining.push_back(u);
    users= remaining;
    current_user = nullptr;

    cout<< "User deleted." << endl;
    saveAll();
}


void UserService::exportHistory(const string& account_number){
    if(current_user == nullptr){cout<< "Error: No user logged in." << endl; return; }
 
    Account* acc = findAccount(account_number);
    if(acc == nullptr){cout<< "Error: Account not found."<< endl; return; }
     if(acc->owner_national_code != current_user->national_code){cout<< "Error: Account does not belong to user." << endl; return; }
 
      string formatted = account_number;
       if(account_number.size() == 16 && account_number.find('-') == string::npos)
        formatted= account_number.substr(0,4)+"-"+account_number.substr(4,4)+"-"+account_number.substr(8,4)+"-"+account_number.substr(12,4);
 
    string filename= "history_" + formatted + ".csv";
 
    ofstream file(filename);
    if(!file.is_open()){cout<< "Error: Could not create file." << endl; return; }
 
    file<< "id,timestamp,type,amount,balance_after,from,to" << endl;
 
    for(const auto& t:transactions){
        if(t.from_acc != account_number && t.to_acc != account_number) continue;
         string sign;
        if(t.type == "DEPOSIT")
            sign= "+";
        else if(t.type == "WITHDRAWAL")
            sign = "-";
          else if(t.type == "TRANSFER" || t.type == "ONLINE_PAYMENT" || t.type == "PAYA")
            sign= (t.from_acc == account_number) ? "-" : "+";
 
        file<< t.id << ","<< t.date << ","<< t.type << ","<< sign << fixed << setprecision(2) << t.amount << ","
        << fixed << setprecision(2) << t.balance_after << ","<< t.from_acc << ","<< t.to_acc<< endl;
    }
 
    file.close();
    cout << "History exported to " << filename << endl;
}



void UserService::loginDirect(const string& national_code){
    current_user=findUser(national_code);
}
 
