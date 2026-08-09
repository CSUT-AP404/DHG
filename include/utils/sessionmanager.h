#ifndef SESSIONMANAGER_H
#define SESSIONMANAGER_H

#include<string>
#include<unordered_map>
#include<ctime>
#include<mutex>
#include<cstdlib>

using namespace std;

struct Session{
    string user_id;
    time_t last_active;
};

class SessionManager{
private:
    unordered_map<string, Session> sessions;
    mutex mtx;
    int timeout_seconds;

    string generateToken(){
        const string chars= "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
        string token;
        for(int i = 0; i < 32; i++) token += chars[rand() % chars.size()];
        return token;
    }

public:
    SessionManager(int timeout_minutes = 15) : timeout_seconds(timeout_minutes * 60){
        srand((unsigned)time(nullptr));
    }

    string createSession(const string& user_id){
        lock_guard<mutex> lock(mtx);
        for(auto it = sessions.begin(); it != sessions.end();){
            if(it->second.user_id == user_id) it = sessions.erase(it);
            else ++it;
        }
          string token = generateToken();
           sessions[token] ={user_id, time(nullptr)};
        return token;
    }

    string validate(const string& token){
        lock_guard<mutex> lock(mtx);
        auto it= sessions.find(token);
        if(it == sessions.end()) return "";
        if(time(nullptr) - it->second.last_active > timeout_seconds){
            sessions.erase(it);
            return ""; 
          }
    it->second.last_active= time(nullptr); 
        return it->second.user_id;
    }

    bool destroy(const string& token){
        lock_guard<mutex> lock(mtx);
        return sessions.erase(token)> 0;
    }
};

#endif